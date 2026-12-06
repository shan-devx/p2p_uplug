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
template <uint8_t N>
struct BytesBuffer{
  private:
    std::array<uint8_t, N> buffer_;

  public:
    std::strong_ordering operator<=>(const BytesBuffer& other) const{
      return buffer_ <=> other.buffer_;
    }
    uint64_t size() const {return buffer_.size();}

    std::array<uint8_t, N> buffer() const {
      return buffer_;
    }

    void save(std::array<uint8_t, N> b){
      buffer_ = b;
    }

    std::vector<uint8_t> serialize() const {
      return std::vector<uint8_t>(std::begin(buffer_), std::end(buffer_));
    }
    int deserialize(std::vector<uint8_t> payload){
      if(payload.size() != buffer_.size()){
        return 1;
      }

      std::copy(payload.begin(), payload.end(), buffer_.begin());
      return 0;
    }
};

typedef BytesBuffer<crypto_sign_BYTES> Sign;
typedef BytesBuffer<crypto_sign_PUBLICKEYBYTES> PublicKey;

struct Message{
  private:
  std::vector<uint8_t> data_;
  PublicKey pk_;

  public:
  std::vector<uint8_t> buffer() const {return data_;}
  PublicKey pk() const {return pk_;}

  std::string user_name() const {
    char b[64];
    sodium_bin2base64(b, sizeof(b), pk_.buffer().data(), pk_.size(), 
        sodium_base64_VARIANT_URLSAFE_NO_PADDING);

    return "user_"+std::string(b);
  }

  void save(std::vector<uint8_t> m, 
    std::array<uint8_t, crypto_sign_PUBLICKEYBYTES> p)
  {
    data_ = std::move(m);
    pk_.save(p);
  }
  uint64_t dsize() const {return data_.size();}

  //[data size][data][public key]
  std::vector<uint8_t> serialize() const{ //[data size][data][public key]
    std::vector<uint8_t> payload(sizeof(uint64_t) + data_.size() 
        + crypto_sign_PUBLICKEYBYTES);

    uint8_t* a = (uint8_t*)payload.data();
    uint64_t size = data_.size();
    memcpy(a, &size, sizeof(size)); a += sizeof(size);

    std::copy(data_.begin(), data_.end(), a); a += data_.size();

    std::vector<uint8_t> sign = pk_.serialize();
    std::copy(sign.begin(), sign.end(), a); a += sign.size();

    return payload;
  }
  int deserialize(std::vector<uint8_t> payload){
    if(payload.size() < sizeof(uint64_t) + crypto_sign_PUBLICKEYBYTES) return 1;

    uint8_t* a = (uint8_t*)payload.data();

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

struct Database{
  private:
    std::map<Sign, Message> database_;
    std::function<void(Message)> on_payload_;

  public:

  void set_on_payload(std::function<void(Message)> lambda){
    on_payload_=std::move(lambda);
  }
  void notify_payload(const Message& m){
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
    
    std::vector<uint8_t> a = Database::db_serialize(database_);
    file.write((char*)a.data(), a.size());

    Log() << "\ndatabase saved\n";
    return 0;
  }
  int load(){
    std::ifstream file(DATABASE_SAVE_PATH, std::ios::binary);
    if(!file){
      Log() << "\nloading database failed\n";
      return 1;
    }

    std::vector<uint8_t> db((std::istreambuf_iterator<char>(file)), 
        std::istreambuf_iterator<char>());
    this->append(db_deserialize(db));

    for(std::pair<Sign, Message> i : database_){
      notify_payload(i.second);
    }
    
    return 0;
  }

  std::map<Sign, Message> db(){
    return database_;
  }
  void push(const std::pair<Sign, Message>& msg){
    database_[msg.first] = msg.second;
  }

  void append(const std::map<Sign, Message>& msg){
    for(std::pair<Sign, Message> i : msg){
      push(i);
    }
  }

  std::vector<Sign> missing(const std::vector<Sign>& keys){
    std::vector<Sign> missing_keys;

    for(Sign i : keys){
      if(database_.find(i) == database_.end()){
        missing_keys.push_back(i);
      }
    }
    return missing_keys;
  }

  std::map<Sign, Message> find(const std::vector<uint8_t>& signs){
    std::vector<Sign> keys = keys_deserialize(signs);
    std::map<Sign, Message> out;

    if(keys.empty()){
      return out;
    }

    for(Sign i : keys){
      if(database_.find(i) != database_.end()){
        out[i] = database_[i];
      }
    }
    return out;
  }

  static int verify_msg(const std::pair<Sign, Message>& msg){
    if(crypto_sign_verify_detached(msg.first.buffer().data(), msg.second.buffer().data(), 
          msg.second.buffer().size(), msg.second.pk().buffer().data()) != 0){
      return 1;
    }
    return 0;
  }

// ------------mess----------------------------------------------
  std::vector<uint8_t> dsigns(){ //[vector size][signs(crypto_sign_BYTES)]
    std::vector<uint8_t> out;
    uint64_t sz = database_.size();
    uint8_t* p = reinterpret_cast<uint8_t*>(&sz);
    out.insert(out.end(), p, p+sizeof(sz));

    for(const auto& [sign, mess] : database_){
      std::vector<uint8_t> serlz = sign.serialize();
      out.insert(out.end(), serlz.begin(), serlz.end());
    }
    return out;
  }
//
//
//[map size][[sign(crypto_sign_BYTES)]
//[message(uint64_t+{sz}+crypto_sign_PUBLICKEYBYTES)]]
  static std::vector<uint8_t> db_pair_serialize(const std::pair<Sign, Message>& pair){
    std::vector<uint8_t> out;
    std::vector<uint8_t> serlz = pair.first.serialize();
    out.insert(out.end(), serlz.begin(), serlz.end());
    serlz = pair.second.serialize();
    out.insert(out.end(), serlz.begin(), serlz.end());

    return out;
  }
  static std::vector<uint8_t> db_serialize(const std::map<Sign, Message>& db){    
    std::vector<uint8_t> out;
    uint64_t sz = db.size();
    uint8_t* p = reinterpret_cast<uint8_t*>(&sz);
    out.insert(out.end(), p, p+sizeof(sz));

    for(const std::pair<Sign, Message>& i : db){
      std::vector<uint8_t> db_pair = db_pair_serialize(i);
      out.insert(out.end(), db_pair.begin(), db_pair.end());
    }
    return out;
  }
  static std::pair<Sign, Message> db_pair_deserialize(const std::vector<uint8_t>& pair){
    std::pair<Sign, Message> out;
    if(out.first.deserialize(std::vector<uint8_t>
          (pair.begin(), pair.begin()+crypto_sign_BYTES)) != 0){
      Log() << "\ndatabase deserialization failed\n";
      return out;
    }
    
    uint8_t *a =(uint8_t*)pair.data()+crypto_sign_BYTES;
    uint64_t size;
    memcpy(&size, a, sizeof(uint64_t));
    if(size > pair.size()-crypto_sign_BYTES){
      Log() << "\ndatabase deserialization failed\n";
      return out;
    }
    if(out.second.deserialize(std::vector<uint8_t>(pair.begin()+crypto_sign_BYTES, 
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
  static std::map<Sign, Message> db_deserialize(const std::vector<uint8_t>& db){//fkd up
    std::map<Sign, Message> out;
    uint64_t sz;
    if(db.size() < sizeof(uint64_t)){
      Log() << "\ndatabase deserizalization failed\n";
      return out;
    }
    memcpy(&sz, db.data(), sizeof(sz));
    std::pair<Sign, Message> pair;
    uint64_t it = sizeof(sz);

    for(int i = 0; i < sz; i++){
      if(it+crypto_sign_BYTES+sizeof(uint64_t) > db.size()){
        Log() << "\ndatabase deserialization failed\n";
        return out;
      }
      uint8_t *a =(uint8_t*)db.data()+it+crypto_sign_BYTES;
      uint64_t size;
      memcpy(&size, a, sizeof(uint64_t));
      if(size > db.size()-it){
        Log() << "\ndatabase deserialization failed\n";
        return out;
      }
      pair = db_pair_deserialize(std::vector<uint8_t>(db.begin()+it,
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

  static std::vector<Sign> keys_deserialize(const std::vector<uint8_t>& keys){
    std::vector<Sign> out;
    uint64_t sz;
    memcpy(&sz, keys.data(), sizeof(sz));
    Sign deserlz;
    uint64_t it = sizeof(sz);

    if ((keys.size()-sizeof(sz))%crypto_sign_BYTES!= 0 
      || (keys.size() - sizeof(sz)) / crypto_sign_BYTES != sz) {
      return out;
    }

    if(sz*deserlz.size()+sizeof(sz) != keys.size()){
      Log() << "\nkeys deserialization failed\n";
      return out;
    }
    for(int i = 0; i < sz; i++){
      if(deserlz.deserialize(std::vector<uint8_t>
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
  static std::vector<uint8_t> keys_serialize(const std::vector<Sign>& keys){
    std::vector<uint8_t> out;
    uint64_t sz = keys.size();
    uint8_t* p = reinterpret_cast<uint8_t*>(&sz);
    out.insert(out.end(), p, p+sizeof(sz));

    for(Sign i : keys){
      std::vector<uint8_t> serlz = i.serialize();
      out.insert(out.end(), serlz.begin(), serlz.end());
    }
    return out;
  }
};

#endif
