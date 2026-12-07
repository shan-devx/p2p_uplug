#include <boost/asio.hpp>
#include <istream>
#include <iostream>
#include <transport/lan.hpp>

using boost::asio::ip::udp;

boost::asio::ip::address_v4 my_ip(boost::asio::io_context& io, const udp::endpoint& peer){
  udp::socket socket(io, udp::v4());
  socket.connect(peer);
  return socket.local_endpoint().address().to_v4();
}
