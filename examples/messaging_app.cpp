#include <memory>
#include <payload/manager.hpp>
#include <transport/manager.hpp>
#include <user.hpp>
#include <iostream>
#include <string>
#include <log.hpp>

int main(){
  Log::init("log_p2p.txt");

  auto db = std::make_shared<Database>();

  UserManager user;
  TransportManager transport(db);
  PayloadManager payload(*db, transport, user);

  if(!user.ok){
    std::string pass;
    std::cout << "\nEnter password for new user account: ";
    std::getline(std::cin, pass);
    user.init_user(pass);
  }
  payload.set_on_payload([](Message payload){
    std::cout << "\n" << payload.user_name() << ":- ";
    for(char i : payload.buffer()){
    std::cout << i;
    }
    std::cout << "\n";
  });
  db->load();

  while(true){
    std::cout << "msg: ";
    std::string msg; std::getline(std::cin, msg);

    std::cout << "password: ";
    std::string pwd; std::getline(std::cin, pwd);
    if(payload.post(msg, pwd) != 0){
      std::cout << "wrong password\n";
    }
    else{
      std::cout << "msg sent\n";
    }
  }
}
