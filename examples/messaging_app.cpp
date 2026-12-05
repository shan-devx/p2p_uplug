#include <payload/manager.hpp>
#include <transport/manager.hpp>
#include <user.hpp>
#include <iostream>
#include <string>
#include <log.hpp>

int main(){
  Log::init("log_p2p.txt");

  Database db;
  // !!!implement database persistence
  
  UserManager user;
  TransportManager transport(db);
  PayloadManager payload(db, transport, user);

  if(!user.ok){
    std::string pass;
    std::cout << "\nEnter password for new user account: ";
    std::cin >> pass; std::cout << "\n";
    user.init_user(pass);
  }

  // !!!print previous chats
  transport.set_on_payload([](Message payload){
    Log() << "\n[MESSAGE]: ";
    for(char i : payload.data()){
      std::cout << i;
    }
    std::cout << "\n";
  });

  while(true){
    std::cout << "msg: ";
    std::string msg; std::cin >> msg;

    std::cout << "password: ";
    std::string pwd; std::cin >> pwd;
    if(payload.post(msg, pwd) != 0){
      std::cout << "wrong password\n";
    }
    else{
      std::cout << "msg sent\n";
    }
  }
}
