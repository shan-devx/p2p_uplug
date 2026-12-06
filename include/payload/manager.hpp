#ifndef PAYLOAD_MANAGER__HPP
#define PAYLOAD_MANAGER__HPP

#include <payload/struct.hpp>
#include <transport/manager.hpp>
#include <user.hpp>
#include <utility>
#include <log.hpp>

class PayloadManager{
  private:
  Database& db_;
  TransportManager& transport_;
  UserManager& user_;

  public:
  PayloadManager(Database& db, TransportManager& tp, UserManager& user) : 
    db_(db), transport_(tp), user_(user){}

  int post(std::string msg, std::string pwd){
    std::array<unsigned char, crypto_sign_BYTES> sign;
    std::array<unsigned char, crypto_sign_SECRETKEYBYTES> sk; 
    if(user_.get_sk(pwd, sk) != 0) return 1;
    unsigned long long sign_len;
    unsigned long long msg_len;
    if(crypto_sign_detached(sign.data(), &sign_len,
      (unsigned char*)msg.data(),
      (unsigned long long)msg.size(), sk.data())!=0){
      Log() << "\nsigning msg failed\n";
      return 1;
    }
    sodium_memzero(sk.data(), sk.size());

    std::array<unsigned char, crypto_sign_PUBLICKEYBYTES> pk;
    if(user_.get_pk(pk)!=0) return 1;

    Sign psign; psign.save(sign);
    Message pmsg; 
    pmsg.save(std::vector<unsigned char>(msg.begin(), msg.end()), pk);
    std::pair<Sign, Message> payload;
    payload.first = psign; payload.second = pmsg;

    db_.push(payload);
    transport_.shout(Database::db_pair_serialize(payload));

    return 0;
  }

  void set_on_payload(std::function<void(Message)> lambda){
    transport_.set_on_payload(lambda);
    db_.set_on_payload(lambda);
  }
};

#endif
