#ifndef _TRANSPORT_MANAGER__HPP_
#define _TRANSPORT_MANAGER__HPP_

#include <boost/asio/io_context.hpp>
#include <boost/asio/signal_set.hpp>
#include <csignal>
#include <cstdint>
#include <functional>
#include <memory>
#include <payload/struct.hpp>
#include <transport/lan.hpp>
#include <vector>

// in future handle bluetooth and Tor too
class TransportManager{
  friend class PayloadManager;

  private:

  Database& db_;
  boost::asio::io_context io_context_;
  LanTransport lan_;
  boost::asio::signal_set signals;

  void shout(const std::vector<uint8_t> &msg){
    lan_.shout(msg, [](){});
  } 

  void set_on_payload(std::function<void(Message)> lambda){
    lan_.set_on_payload(lambda);
  }

  public:
  TransportManager(std::shared_ptr<Database> db) : db_(*db), lan_(*db, io_context_),
  signals(io_context_, SIGINT, SIGTERM){

    signals.async_wait([db](const boost::system::error_code& e, int n){
      if(!e){
        db->save();
        exit(1);
      }
    });
  }
};

#endif
