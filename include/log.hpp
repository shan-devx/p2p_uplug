#ifndef _LOG__HPP_
#define _LOG__HPP_

#include <fstream>
#include <mutex>
#include <string>
#include <iostream>

class Log{
  private:
    static inline std::ofstream file_;
    static inline std::mutex mutex_;
  public:
    template<typename T>
    Log& operator<<(const T& msg){
      std::lock_guard<std::mutex> lock(mutex_);

      if(file_){
        file_ << msg;
        file_.flush();
      }

      return *this;
    }

    static void init(std::string name){
      std::lock_guard<std::mutex> lock(mutex_);
      file_.open(name, std::ios::app);
    }
};

#endif
