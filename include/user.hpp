#ifndef __USER_HPP__
#define __USER_HPP__

#include <array>
#include <cstring>
#include <sodium.h>
#include <iostream>
#include <fstream>
#include <sodium/utils.h>
#include <transport/lan.hpp>

// change it later (to support cross platform)
#define USER_SK_SAVE_PATH "./p2p_key"
#define USER_PK_SAVE_PATH "./p2p_key.pub"

class UserManager{
  private:
  unsigned char pk_[crypto_sign_PUBLICKEYBYTES];

  public:
  bool ok = true;

  UserManager(){
    if (sodium_init() < 0) {
      std::clog << "\nerror loding sodium library\n";
    }
    std::ifstream file(USER_PK_SAVE_PATH, std::ios::binary);
    if(!file.is_open()){
      std::clog << "\nUser is not initizalized\n";
      this->ok = false;
    }

    unsigned char pk[crypto_sign_PUBLICKEYBYTES];
    file.read((char*)pk, sizeof pk);
    
    memcpy(this->pk_, pk, sizeof this->pk_);
  }
  int init_user(std::string passwd){
    unsigned char pk[crypto_sign_PUBLICKEYBYTES];
    unsigned char sk[crypto_sign_SECRETKEYBYTES];

    if(crypto_sign_keypair(pk, sk) != 0){
      std::clog << "\ninit_user failed\n";
      return 1;
    };
    memcpy(this->pk_, pk, crypto_sign_PUBLICKEYBYTES);


    // encrypt secret key
    unsigned char salt[crypto_pwhash_SALTBYTES];
    unsigned char key[crypto_secretbox_KEYBYTES];

    randombytes_buf(salt, sizeof salt);

    if(crypto_pwhash(key, sizeof key, passwd.data(), passwd.size(),
      salt, crypto_pwhash_OPSLIMIT_INTERACTIVE, 
      crypto_pwhash_MEMLIMIT_INTERACTIVE, crypto_pwhash_ALG_DEFAULT) != 0)
    {
    std::clog << "\nerror while running crypto_pwhash()\n";
    return 1;
    }

    unsigned char nonce[crypto_secretbox_NONCEBYTES];
    randombytes_buf(nonce, sizeof nonce);
    unsigned char out[crypto_secretbox_MACBYTES + sizeof sk];

    if(crypto_secretbox_easy(out, sk, sizeof sk, nonce, key) != 0){
        std::clog << "\nerror while running crypto_secretbox_easy()\n";
        return 1;
    }

    // saving
    std::ofstream file(USER_SK_SAVE_PATH, std::ios::binary);
    if(!file){
      std::clog << "\nerror opening sk save path\n";
      return 1;
    }

    file.write(reinterpret_cast<const char*>(salt), sizeof salt);
    file.write(reinterpret_cast<const char*>(nonce), sizeof nonce);
    file.write(reinterpret_cast<const char*>(out), sizeof out);
    file.close();

    file.open(USER_PK_SAVE_PATH, std::ios::binary);
    if(!file){
      std::clog << "\nerror opening pk save path\n";
      return 1;
    }
    file.write(reinterpret_cast<const char*>(pk), sizeof pk);
    file.close();

    sodium_memzero(sk, sizeof sk);
    sodium_memzero(key, sizeof key);

    return 0;
  }

  int get_sk(const std::string& passwd, 
    std::array<unsigned char, crypto_sign_SECRETKEYBYTES>& sk){
    std::fstream file(USER_SK_SAVE_PATH);
    if(!file){
      std::clog << "\nsk file doesn't exist\n";
      return 1;
    }

    unsigned char key[crypto_pwhash_SALTBYTES+crypto_secretbox_NONCEBYTES
      +crypto_secretbox_MACBYTES+crypto_sign_SECRETKEYBYTES];
    file.read((char*)key, sizeof key);

    unsigned char salt[crypto_pwhash_SALTBYTES];
    unsigned char nonce[crypto_secretbox_NONCEBYTES];
    unsigned char encrypted[crypto_secretbox_MACBYTES+crypto_sign_SECRETKEYBYTES];
    memcpy(salt, key, sizeof salt);
    memcpy(nonce, key+sizeof salt, sizeof nonce);
    memcpy(encrypted, key + sizeof salt + sizeof nonce, sizeof encrypted);

    unsigned char pwkey[crypto_secretbox_KEYBYTES];
    if(crypto_pwhash(pwkey, sizeof pwkey, passwd.data(), passwd.size(),
          salt, crypto_pwhash_OPSLIMIT_INTERACTIVE, 
      crypto_pwhash_MEMLIMIT_INTERACTIVE, crypto_pwhash_ALG_DEFAULT) != 0)
    {
      std::clog << "\nerror while running crypto_pwhash()\n";
      return 1;
    }
    
    unsigned char decrypted[crypto_sign_SECRETKEYBYTES];
    if(crypto_secretbox_open_easy(decrypted, encrypted, sizeof encrypted, 
          nonce, pwkey) != 0)
    {
      std::clog << "\nerror getting secret key\n";
      return 1;
    }

    memcpy(sk.data(), decrypted, sizeof decrypted);

    sodium_memzero(decrypted, sizeof decrypted);
    sodium_memzero(pwkey, sizeof pwkey);
    
    return 0;
  };

  int get_pk(std::array<unsigned char, crypto_sign_PUBLICKEYBYTES>& pk){
    std::ifstream file(USER_PK_SAVE_PATH, std::ios::binary);
    if(!file){
      std::clog << "\nerror sk file doesn't exist\n";
      return 1;
    }

    file.read((char *)pk.data(), sizeof(pk));

    return 0;
  }
};

#endif
