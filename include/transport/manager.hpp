#ifndef _TRANSPORT_MANAGER__HPP_
#define _TRANSPORT_MANAGER__HPP_

#include <functional>
#include <payload/struct.hpp>
#include <transport/lan.hpp>
#include <vector>

// in future handle bluetooth and Tor too
class TransportManager{
  friend class PayloadManager;

  private:
  Database& db_;
  LanTransport lan_;

  void shout(const std::vector<char> &msg){
    lan_.shout(msg, [](){});
  } 

  public:
  TransportManager(Database& db) : db_(db), lan_(db){}

  void set_on_payload(std::function<void(Message)> lambda){
    lan_.set_on_payload(lambda);
  }
  
};

#endif
