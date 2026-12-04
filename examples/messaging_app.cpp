#include <payload/manager.hpp>
#include <transport/manager.hpp>
#include <user.hpp>
#include <iostream>
#include <string>

int main(){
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
    std::cout << "[MESSAGE]: ";
    for(char i : payload.data()){
      std::cout << i;
    }
    std::cout << "\n";
  });

  std::string msg; std::cin >> msg;
  std::string pwd; std::cin >> pwd;
  payload.post(msg, pwd);

  std::cin.get();
}
