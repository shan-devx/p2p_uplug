#ifndef __LAN_HPP__
#define __LAN_HPP__

#include <array>
#include <boost/asio.hpp>
#include <boost/asio/completion_condition.hpp>
#include <boost/asio/read.hpp>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <istream>
#include <utility>
#include <vector>
#include <thread>
#include <queue>
#include <memory.h>
#include <iostream>
#include <sodium.h>
#include <payload/struct.hpp>
#include <log.hpp>

#define INTRODUCER_WAIT 5
#define USER_PIPE_PORT 60009
#define INTRODUCER_PORT 60007

using boost::asio::ip::udp;
using boost::asio::ip::tcp;

boost::asio::ip::address_v4 my_ip(boost::asio::io_context& io, const udp::endpoint& peer);

struct msg_pair{
  std::array<uint8_t, sizeof(uint64_t)> header;
  std::vector<uint8_t> msg;
  std::function<void()> lambda;
};
class LanUserPipePeers : public std::enable_shared_from_this<LanUserPipePeers>{
  private:
    tcp::socket socket_;
    std::queue<msg_pair> send_queue_;
    bool sending_=false;


    void raw_send(){
      if(sending_ || send_queue_.empty()) return;

      sending_ = true;
      auto msg = std::make_shared<msg_pair>(std::move(send_queue_.front()));
      send_queue_.pop();

      auto self = shared_from_this();

      boost::asio::async_write(socket_, 
        boost::asio::buffer(msg->header), 
        [msg, self](const boost::system::error_code& e, std::size_t bytes){
          if(!e){
            Log() << "\n" << bytes << " sent\n";
            boost::asio::async_write(self->socket_,
              boost::asio::buffer(msg->msg),
              [msg, self](const boost::system::error_code& e, std::size_t bytes){
              self->sending_ = false;
              if(!e){
                Log() << "\n" << bytes << " sent\n";
              }

              if(msg->lambda){
                msg->lambda();
              }
              self->raw_send();
            });
          }
          else{
            Log() << "\nsending failed\n";
            self->sending_ = false;
            return;
          }
      });
    }

  public:
    LanUserPipePeers(boost::asio::io_context& io_context) : socket_(io_context){}

    typedef std::shared_ptr<LanUserPipePeers> pointer;
    static pointer create(boost::asio::io_context& io_context){
      return pointer(new LanUserPipePeers(io_context));
    }

    tcp::socket& socket(){
      return socket_;
    }

    void send(std::vector<uint8_t> msg, std::function<void()> const lambda){
      // !!! not sure if it will work cross platform(for struct n stuff)
      auto self = shared_from_this();
      boost::asio::post(socket_.get_executor(), [msg, lambda, self]()
        {
          std::array<uint8_t, sizeof(uint64_t)> prepend;
          uint64_t a = (uint64_t)msg.size();
          memcpy(prepend.data(), &a, sizeof(uint64_t));

          self->send_queue_.push(std::move(msg_pair(prepend, msg, lambda)));

          self->raw_send();
        });
    }

    void read(boost::asio::streambuf &recv_buff, std::function<
        void(const boost::system::error_code& e, std::size_t bytes)> const lambda){
      auto self = shared_from_this();
      boost::asio::post(socket_.get_executor(),[self, lambda, &recv_buff](){
          auto prepend = std::make_shared<std::vector<uint8_t>>(sizeof(uint64_t));
        boost::asio::async_read(self->socket_, boost::asio::buffer(*prepend), 
        [prepend, lambda, self, &recv_buff](const boost::system::error_code& e, std::size_t bytes){
        if(!e){
          uint64_t len; memcpy(&len, prepend->data(), sizeof(len));
          boost::asio::async_read(self->socket_, recv_buff, 
            boost::asio::transfer_exactly(len), 
            [lambda](const boost::system::error_code& e, size_t bytes){
              lambda(e, bytes);
            });
        }
        else{
          lambda(e,bytes);
        }
        });
      });
    }
};

class LanTransport{
  private:
  boost::asio::io_context& io_context_;
  
  boost::asio::steady_timer introducer_timer_;
  udp::socket introducer_socket_;
  std::thread introducer_thread_;
  std::array<char, 128> recv_buff_;
  udp::endpoint sender_endpoint_;

  tcp::endpoint user_pipe_endpoint_;
  tcp::acceptor user_pipe_acceptor_;
  std::vector<LanUserPipePeers::pointer> user_pipe_peers_;
  std::vector<LanUserPipePeers::pointer> connected_pipe_peers_;

  Database& database_;

  std::function<void(Message)> on_payload_;

  // thinking of replacing with callback registry
  void handshake_send_db(LanUserPipePeers::pointer peer, std::function<void()> const& lambda){
    auto signs = std::make_shared<std::vector<uint8_t>>(database_.dsigns());
    // send signatures
    peer->send(*signs, [signs,this,peer,lambda](){
      auto buffer = std::make_shared<boost::asio::streambuf>();
      // peer ask for missing messages
      peer->read(*buffer, 
        [buffer, peer,this,lambda](const boost::system::error_code& e, size_t bytes){
          if(!e){
            std::istream is(buffer.get());
            std::vector<uint8_t> b(buffer->size());
            is.read((char*)b.data(), b.size());

            // send messages
            std::shared_ptr<std::vector<uint8_t>> peer_missing 
              = std::make_shared<std::vector<uint8_t>>(Database::db_serialize(database_.find(b)));
            peer->send(*peer_missing,
              [peer, peer_missing,lambda](){

              lambda();
              }); 
          }
      });
    });
  }
  void handshake_receive_db(LanUserPipePeers::pointer peer, std::function<void()> const& lambda){
    auto buffer = std::make_shared<boost::asio::streambuf>();
    // receive signatures
    peer->read(*buffer, 
      [buffer,peer, this,lambda](const boost::system::error_code& e, size_t bytes){
        if(!e){
          std::istream is(buffer.get());
          std::vector<uint8_t> b(buffer->size());
          is.read((char*)b.data(), b.size());
          // ask for missing messages
          auto missing
            = std::make_shared<std::vector<uint8_t>>(
              Database::keys_serialize(database_.missing(Database::keys_deserialize(b))));
          peer->send(*missing, [missing,peer,this,lambda](){
            // receive missing messages
            auto msg = std::make_shared<boost::asio::streambuf>();
            peer->read(*msg, 
              [msg,this,lambda, peer](const boost::system::error_code& e, size_t bytes){
              if(!e){
                std::istream is(msg.get());
                std::vector<uint8_t> b(msg->size());
                is.read((char*)b.data(), b.size());
                std::map<Sign, Message> desrlz = Database::db_deserialize(b);
                database_.append(desrlz);
                for(std::pair<Sign, Message> i : desrlz){
                  notify_payload(i.second);
                }

                lambda();
              }
            });
          });
        }
    });
  }

  void start_introducer(){ // brodcast mine tcp pipe port
    introducer_timer_.expires_after(boost::asio::chrono::seconds(INTRODUCER_WAIT));
    introducer_timer_.async_wait([this](const boost::system::error_code& e){
      if(!e){
        std::string msg = "P2P_INTRODUCER"+
          std::to_string(user_pipe_acceptor_.local_endpoint().port());

          Log() << "\nintroducer sent (" << msg << ")\n";

        introducer_socket_.send_to(boost::asio::buffer(msg),
            udp::endpoint(boost::asio::ip::address_v4::broadcast(), 60007));
      }
      start_introducer();
    });
  }

  void introducer_listener(){ // listening for other's broadcast
    introducer_socket_.async_receive_from(boost::asio::buffer(recv_buff_),
      sender_endpoint_, [this](const boost::system::error_code& e, std::size_t bytes){
        if(!e){
          LanUserPipePeers::pointer peer = LanUserPipePeers::create(io_context_);

          std::string m(recv_buff_.data(), bytes);
          Log() << "\nreceived\n" << m;
          unsigned short port = static_cast<unsigned short>(std::stoi(m.substr(14)));
          tcp::endpoint connected_pipe_endpoint{sender_endpoint_.address(), port};

          if(connected_pipe_endpoint.address() ==  // echo 
              my_ip(io_context_, sender_endpoint_)){ introducer_listener(); return; }
          for(auto i : connected_pipe_peers_){ // already connected user pipes
            if(i->socket().remote_endpoint() == connected_pipe_endpoint){
              introducer_listener();
              return;
            }
          }
          // already other user connected to user's pipe(no need to do it 2 way)
          for(auto i : user_pipe_peers_){ 
            if(i->socket().remote_endpoint() == connected_pipe_endpoint){
              introducer_listener();
              return;
            }
          }

          auto local_ip = my_ip(io_context_, sender_endpoint_);
          auto remote_ip = sender_endpoint_.address().to_v4();
          if(local_ip >= remote_ip){
            introducer_listener();
            return;
          }

          peer->socket().async_connect(connected_pipe_endpoint, 
            [this, peer](const boost::system::error_code& e){
              if(!e){
                Log() << "\nconnected to peer\n";
                connected_pipe_peers_.push_back(peer);


                handshake_send_db(peer, [this, peer](){
                  handshake_receive_db(peer, [this, peer](){
                    Log() << "\nhandshake a complete\n";
                    payload_listener(peer);
                  });
                });

              }
            }
          );
        }
        introducer_listener();
      });
  }

  void user_pipe(){ // mine tcp pipe
    LanUserPipePeers::pointer peer = LanUserPipePeers::create(io_context_);

    user_pipe_acceptor_.async_accept(peer->socket(), 
        [this, peer](const boost::system::error_code& e)
      {
        if(!e){

        //temporary
          for(auto i : connected_pipe_peers_){
            if(i->socket().remote_endpoint() == peer->socket().remote_endpoint()){
              user_pipe();
              return;
            }
          }
          for(auto i : user_pipe_peers_){
            if(i->socket().remote_endpoint() == peer->socket().remote_endpoint()){
              user_pipe();
              return;
            }
          }

          user_pipe_peers_.push_back(peer);

          handshake_receive_db(peer, [this, peer](){
            handshake_send_db(peer, [this, peer](){
              Log() << "\nhandshake b complete\n";
              payload_listener(peer);
            });
          });

        }
        user_pipe();
      });
  }

  void payload_listener(LanUserPipePeers::pointer peer){
      auto buffer = std::make_shared<boost::asio::streambuf>();
      peer->read(*buffer, 
      [buffer, this, peer](const boost::system::error_code & e, std::size_t size){
        if(!e){
          std::istream is(buffer.get());
          std::vector<uint8_t> b(buffer->size());
          is.read((char*)b.data(), b.size());
          
          std::pair<Sign, Message> pair = Database::db_pair_deserialize(b);
          if(pair.second.dsize() > 0){
            database_.push(pair);
            notify_payload(pair.second);
          }
          payload_listener(peer);
        }
        else{
          if(std::erase(connected_pipe_peers_, peer)){
            Log() << "\nconnected pipe peer disconnected\n";
          }
          if(std::erase(user_pipe_peers_, peer)){
            Log() << "\nuser pipe peer disconnected\n";
          }
        }
      });
  }

  void start(){
    user_pipe();
    start_introducer();
    introducer_listener();
    
    introducer_thread_ = std::thread([this](){
      io_context_.run();
    });
  }

  void notify_payload(Message payload){
    if(on_payload_){
      on_payload_(payload);
    }
  }

  public:
  LanTransport(Database& p, boost::asio::io_context& io) :io_context_(io), 
    introducer_timer_(io_context_), 
    introducer_socket_(io_context_, udp::endpoint(udp::v4(), INTRODUCER_PORT)),
    user_pipe_endpoint_(tcp::v4(), USER_PIPE_PORT),
    user_pipe_acceptor_(io_context_, user_pipe_endpoint_), database_(p)
  {
    introducer_socket_.set_option(boost::asio::socket_base::broadcast(true));
    start();
  }
  ~LanTransport(){
    io_context_.stop();
    if(introducer_thread_.joinable()) introducer_thread_.join();
  }
  void shout(const std::vector<uint8_t> &msg, std::function<void()> const& lambda){
    for(LanUserPipePeers::pointer i : connected_pipe_peers_){
      i->send(msg, lambda);
    }
    for(LanUserPipePeers::pointer i : user_pipe_peers_){
      i->send(msg, lambda);
    }
  }

  void set_on_payload(std::function<void(Message)> lambda){
    on_payload_ = std::move(lambda);
  }
};

#endif
