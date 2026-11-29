#ifndef __PAYLOAD_HPP__
#define __PAYLOAD_HPP__

#include <algorithm>
#include <compare>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <vector>
#include <sodium.h>
#include <array>
#include <map>

// ig serialization and deseriazation is most vulnerable to attack
template <unsigned int N>
struct CharBuffer{
  private:
    std::array<char, N> buffer_;

  public:
    std::strong_ordering operator<=>(const CharBuffer& other) const{
      return buffer_ <=> other.buffer_;
    }
    size_t size(){return buffer_.size();}

    unsigned char* data(){
      return (unsigned char*)buffer_.data();
    }

    void save(std::array<char, N> b){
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
  public:
  std::vector<unsigned char> data;
  CharBuffer<crypto_sign_PUBLICKEYBYTES> pk; // acts a username too 

  size_t dsize(){return data.size();}
  std::vector<char> serialize() const{ //[data size][data][public key]
    std::vector<char> payload(sizeof(uint64_t) + data.size() + crypto_sign_PUBLICKEYBYTES);

    char* a = (char*)payload.data();
    uint64_t size = data.size();
    memcpy(a, &size, sizeof(size)); a += sizeof(size);

    std::copy(data.begin(), data.end(), a); a += data.size();

    std::vector<char> sign = pk.serialize();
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
    data.resize(size);

    std::copy(a, a+data.size(), data.begin()); a += data.size();

    if(pk.deserialize({a, payload.data()+payload.size()})){
      data.clear();
      return 1;
    }

    return 0;
  }
};

// serialization n deserialization approch is unconsistant
struct Database{
  private:
    std::map<Sign, Message> database_;

    int verify_msg(std::pair<Sign, Message> msg){
      if(crypto_sign_verify_detached(msg.first.data(), msg.second.data.data(), 
            msg.second.data.size(), msg.second.pk.data()) != 0){
        return 0;
      }
      return 1;
    }

  public:
    std::vector<char> db(){
      return db_serialize(database_);
    }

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
      if(keys.empty()){
        std::clog << "\ndeserializing keys failed\n";
      }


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
        std::clog << "\ndeserializing keys failed\n";
        return db_serialize(database_);
      }

      for(Sign i : keys){
        if(database_.find(i) != database_.end()){
          out[i] = database_[i];
        }
      }
      return db_serialize(database_);
    }

    void dpush(std::vector<char>& new_msg){
      std::map<Sign, Message> desrlz=db_deserialize(new_msg);
      for(std::pair<Sign, Message> i : desrlz){
        if(verify_msg(i)){
          database_[i.first] = i.second;
        }
        else{
          std::clog << "\nMessage verification failed\n";
        }
      }
    }

// ------------mess----------------------------------------------
//[map size][[sign(crypto_sign_BYTES)]
//[message(uint64_t+{sz}+crypto_sign_PUBLICKEYBYTES)]]
std::vector<char> db_serialize(const std::map<Sign, Message>& db){    
    std::vector<char> out;
    size_t sz = db.size();
    char* p = reinterpret_cast<char*>(&sz);
    out.insert(out.end(), p, p+sizeof(sz));

    for(const auto& [sign, msg] : db){
      std::vector<char> serlz = sign.serialize();
      out.insert(out.end(), serlz.begin(), serlz.end());

      serlz = msg.serialize();
      out.insert(out.end(), serlz.begin(), serlz.end());
    }
    return out;
  }
  std::map<Sign, Message> db_deserialize(std::vector<char> db){//fkd up
    std::map<Sign, Message> out;
    size_t sz;
    memcpy(&sz, db.data(), sizeof(sz));
    Sign sign_d;
    Message msg_d;
    int it = sizeof(sz);

    for(int i = 0; i < sz; i++){
      if(sign_d.deserialize(std::vector<char>
            (db.begin()+it, db.begin()+it+crypto_sign_BYTES)) != 0){
        std::clog << "\ndatabase deserialization failed\n";
        return out;
      }
      it += crypto_sign_BYTES;
      
      char *a =(char*)db.data()+it;
      uint64_t size;
      memcpy(&size, a, sizeof(uint64_t));
      if(size > db.size()-it){
        std::cout <<"size:"<< size << "\ndb.size:" << db.size()-it << "\n";
        std::clog << "\ndatabase deserialization failed\n";
        return out;
      }
      if(msg_d.deserialize(std::vector<char>(db.begin()+it, 
              db.begin()+it+size+sizeof(uint64_t)+crypto_sign_PUBLICKEYBYTES)) != 0){
        std::clog << "\n!!!database deseriazlization failed\n";
        return out;
      }
      out[sign_d]=msg_d;
      it += size+sizeof(uint64_t)+crypto_sign_PUBLICKEYBYTES;
    }
    return out;
  }

  std::vector<Sign> keys_deserialize(std::vector<char>& keys){
    std::vector<Sign> out;
    size_t sz;
    memcpy(&sz, keys.data(), sizeof(sz));
    Sign deserlz;
    int it = sizeof(sz);

    if(sz*deserlz.size()+sizeof(sz) != keys.size()){
      std::clog << "\nkeys deserialization failed\n";
      return out;
    }
    for(int i = 0; i < sz; i++){
      if(deserlz.deserialize(std::vector<char>
            (keys.begin()+it, keys.begin()+it+crypto_sign_BYTES)) != 0){
        std::clog << "\nkey deserialization failed\n";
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
