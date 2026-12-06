#ifndef __PAYLOAD_HPP__
#define __PAYLOAD_HPP__

#include <algorithm>
#include <compare>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <functional>
#include <ios>
#include <string>
#include <vector>
#include <sodium.h>
#include <array>
#include <map>
#include <log.hpp>

#define DATABASE_SAVE_PATH "./db.bin"

// ig serialization and deseriazation is most vulnerable to attack
template <unsigned int N>
struct CharBuffer{
  private:
    std::array<unsigned char, N> buffer_;

  public:
    std::strong_ordering operator<=>(const CharBuffer& other) const{
      return buffer_ <=> other.buffer_;
    }
    size_t size(){return buffer_.size();}

    unsigned char* data(){
      return (unsigned char*)buffer_.data();
    }

    void save(std::array<unsigned char, N> b){
      buffer_ = b;
    }

    std::vector<char> serialize() const {
      return std::vector<char>(std::begin(buffer_), std::end(buffer_));
    }
    int deserialize(std::vector<char> payload){
      if(payload.size() != buffer_.size()){
        return 1;
      }

      std::copy(payload.begin(), payload.end(), buffer_.begin());
      return 0;
    }
};

typedef CharBuffer<crypto_sign_BYTES> Sign;

struct Message{
  private:
  std::vector<unsigned char> data_;
  CharBuffer<crypto_sign_PUBLICKEYBYTES> pk_; // acts a username too 

  public:
  std::vector<unsigned char> data(){return data_;}
  unsigned char* pk(){return pk_.data();}

  std::string user_name(){
    char b[64];
    sodium_bin2base64(b, sizeof(b), pk_.data(), pk_.size(), 
        sodium_base64_VARIANT_URLSAFE_NO_PADDING);

    return "user_"+std::string(b);
  }

  void save(std::vector<unsigned char> m, 
    std::array<unsigned char, crypto_sign_PUBLICKEYBYTES> p)
  {
    data_ = std::move(m);
    pk_.save(p);
  }
  size_t dsize(){return data_.size();}
  std::vector<char> serialize() const{ //[data size][data][public key]
    std::vector<char> payload(sizeof(uint64_t) + data_.size() 
        + crypto_sign_PUBLICKEYBYTES);

    char* a = (char*)payload.data();
    uint64_t size = data_.size();
    memcpy(a, &size, sizeof(size)); a += sizeof(size);

    std::copy(data_.begin(), data_.end(), a); a += data_.size();

    std::vector<char> sign = pk_.serialize();
    std::copy(sign.begin(), sign.end(), a); a += sign.size();

    return payload;
  }
  int deserialize(std::vector<char> payload){
    if(payload.size() < sizeof(uint64_t) + crypto_sign_PUBLICKEYBYTES) return 1;

    char* a = (char*)payload.data();

    uint64_t size;
    memcpy(&size, a, sizeof(uint64_t)); a += sizeof(uint64_t);
    if(size != payload.size() - sizeof(uint64_t) - crypto_sign_PUBLICKEYBYTES) 
      return 1;
    data_.resize(size);

    std::copy(a, a+data_.size(), data_.begin()); a += data_.size();

    if(pk_.deserialize({a, payload.data()+payload.size()})){
      data_.clear();
      return 1;
    }

    return 0;
  }
};

// serialization n deserialization approch is unconsistant
// remove all the d- type function whcih deserialize and serialize by themself
struct Database{
  private:
    std::map<Sign, Message> database_;
    std::function<void(Message)> on_payload_;

  public:
  static int verify_msg(std::pair<Sign, Message> msg){
    if(crypto_sign_verify_detached(msg.first.data(), msg.second.data().data(), 
          msg.second.data().size(), msg.second.pk()) != 0){
      return 1;
    }
    return 0;
  }

  void set_on_payload(std::function<void(Message)> lambda){
    on_payload_=std::move(lambda);
  }
  void notify_payload(Message m){
    if(on_payload_){
      on_payload_(m);
    }
  }

  int save(){
    std::ofstream file(DATABASE_SAVE_PATH, std::ios::trunc);
    if(!file){
      Log() << "\nsaving database failed\n";
      return 1;
    }
    
    std::vector<char> a = Database::db_serialize(database_);
    file.write(a.data(), a.size());

    Log() << "\ndatabase saved\n";
    return 0;
  }
  int load(){
    std::ifstream file(DATABASE_SAVE_PATH, std::ios::binary);
    if(!file){
      Log() << "\nloading database failed\n";
      return 1;
    }

    std::vector<char> db((std::istreambuf_iterator<char>(file)), 
        std::istreambuf_iterator<char>());
    this->append(db_deserialize(db));

    for(std::pair<Sign, Message> i : database_){
      notify_payload(i.second);
    }
    
    return 0;
  }

  std::vector<char> ddb(){
    return db_serialize(database_);
  }
  void push(std::pair<Sign, Message> msg){
    database_[msg.first] = msg.second;
  }

  void append(const std::map<Sign, Message>& msg){
    for(std::pair<Sign, Message> i : msg){
      push(i);
    }
  }

  //----------for networking----------------------------------------------
  std::vector<char> dsigns(){ //[vector size][signs(crypto_sign_BYTES)]
    std::vector<char> out;
    size_t sz = database_.size();
    char* p = reinterpret_cast<char*>(&sz);
    out.insert(out.end(), p, p+sizeof(sz));

    for(const auto& [sign, mess] : database_){
      std::vector<char> serlz = sign.serialize();
      out.insert(out.end(), serlz.begin(), serlz.end());
    }
    return out;
  }

  std::vector<char> dmissing(std::vector<char>& db){
    std::vector<Sign> missing_keys;
    std::vector<Sign> keys = keys_deserialize(db);

    for(Sign i : keys){
      if(database_.find(i) == database_.end()){
        missing_keys.push_back(i);
      }
    }
    return keys_serialize(missing_keys);
  }

  std::vector<char> dfind(std::vector<char>& signs){
    std::vector<Sign> keys = keys_deserialize(signs);
    std::map<Sign, Message> out;

    if(keys.empty()){
      return db_serialize(out);
    }

    for(Sign i : keys){
      if(database_.find(i) != database_.end()){
        out[i] = database_[i];
      }
    }
    return db_serialize(out);
  }

  void dappend(const std::vector<char>& msg){
    std::map<Sign,Message> desrlz = db_deserialize(msg);
    append(desrlz);
  }



// ------------mess----------------------------------------------
//[map size][[sign(crypto_sign_BYTES)]
//[message(uint64_t+{sz}+crypto_sign_PUBLICKEYBYTES)]]
  static std::vector<char> db_pair_serialize(const std::pair<Sign, Message>& pair){
    std::vector<char> out;
    std::vector<char> serlz = pair.first.serialize();
    out.insert(out.end(), serlz.begin(), serlz.end());
    serlz = pair.second.serialize();
    out.insert(out.end(), serlz.begin(), serlz.end());

    return out;
  }
  std::vector<char> db_serialize(const std::map<Sign, Message>& db){    
    std::vector<char> out;
    size_t sz = db.size();
    char* p = reinterpret_cast<char*>(&sz);
    out.insert(out.end(), p, p+sizeof(sz));

    for(const std::pair<Sign, Message>& i : db){
      std::vector<char> db_pair = db_pair_serialize(i);
      out.insert(out.end(), db_pair.begin(), db_pair.end());
    }
    return out;
  }
  static std::pair<Sign, Message> db_pair_deserialize(const std::vector<char>& pair){
    std::pair<Sign, Message> out;
    if(out.first.deserialize(std::vector<char>
          (pair.begin(), pair.begin()+crypto_sign_BYTES)) != 0){
      Log() << "\ndatabase deserialization failed\n";
      return out;
    }
    
    char *a =(char*)pair.data()+crypto_sign_BYTES;
    uint64_t size;
    memcpy(&size, a, sizeof(uint64_t));
    if(size > pair.size()-crypto_sign_BYTES){
      Log() << "\ndatabase deserialization failed\n";
      return out;
    }
    if(out.second.deserialize(std::vector<char>(pair.begin()+crypto_sign_BYTES, 
            pair.begin()+crypto_sign_BYTES+size+sizeof(uint64_t)+crypto_sign_PUBLICKEYBYTES)) != 0){
      Log() << "\n!!!database deseriazlization failed\n";
      return out;
    }

    if(verify_msg(out) == 0){
      return out;
    }
    else{
      Log() << "\npair verification failed\n";
      return {};
    }
  }
  static std::map<Sign, Message> db_deserialize(const std::vector<char>& db){//fkd up
    std::map<Sign, Message> out;
    size_t sz;
    if(db.size() < sizeof(size_t)){
      Log() << "\ndatabase deserizalization failed\n";
      return out;
    }
    memcpy(&sz, db.data(), sizeof(sz));
    std::pair<Sign, Message> pair;
    size_t it = sizeof(sz);

    for(int i = 0; i < sz; i++){
      if(it+crypto_sign_BYTES+sizeof(uint64_t) > db.size()){
        Log() << "\ndatabase deserialization failed\n";
        return out;
      }
      char *a =(char*)db.data()+it+crypto_sign_BYTES;
      uint64_t size;
      memcpy(&size, a, sizeof(uint64_t));
      if(size > db.size()-it){
        Log() << "\ndatabase deserialization failed\n";
        return out;
      }
      pair = db_pair_deserialize(std::vector<char>(db.begin()+it,
        db.begin()+it+crypto_sign_BYTES+size+sizeof(int64_t)+crypto_sign_PUBLICKEYBYTES));
      it += crypto_sign_BYTES+size+sizeof(int64_t)+crypto_sign_PUBLICKEYBYTES;

      if(verify_msg(pair) == 0){
        out[pair.first] = pair.second;
      }
      else{
        Log() << "\npair verification failed\n";
      }
    }
    return out;
  }

  std::vector<Sign> keys_deserialize(std::vector<char>& keys){
    std::vector<Sign> out;
    size_t sz;
    memcpy(&sz, keys.data(), sizeof(sz));
    Sign deserlz;
    size_t it = sizeof(sz);

    if ((keys.size()-sizeof(sz))%crypto_sign_BYTES!= 0 
      || (keys.size() - sizeof(sz)) / crypto_sign_BYTES != sz) {
      return out;
    }

    if(sz*deserlz.size()+sizeof(sz) != keys.size()){
      Log() << "\nkeys deserialization failed\n";
      return out;
    }
    for(int i = 0; i < sz; i++){
      if(deserlz.deserialize(std::vector<char>
            (keys.begin()+it, keys.begin()+it+crypto_sign_BYTES)) != 0){
        Log() << "\nkey deserialization failed\n";
        it+= crypto_sign_BYTES;
        continue;
      };
      it+=crypto_sign_BYTES;

      out.push_back(deserlz);
    }
    return out;
  }
  //[vector size][signs(crypto_sign_BYTES)]
  std::vector<char> keys_serialize(std::vector<Sign>& keys){
    std::vector<char> out;
    size_t sz = keys.size();
    char* p = reinterpret_cast<char*>(&sz);
    out.insert(out.end(), p, p+sizeof(sz));

    for(Sign i : keys){
      std::vector<char> serlz = i.serialize();
      out.insert(out.end(), serlz.begin(), serlz.end());
    }
    return out;
  }
  //--------------------------------------------------------------------------------
};

#endif
