# p2p_uplug
C++ library for peer to peer payload transfer and synchronization(over LAN for now)

<img width="1339" height="740" alt="image" src="https://github.com/user-attachments/assets/c3bc21a6-6b4b-4276-b7b1-6302da10f97d" />

# Dependencies
- Cmake (v3.14+)
- C++20 compatible compiler (g++)
- Boost.asio library
- libsodium library

# How to Build it (LINUX)
1. **Clone the repository**
```bash
git clone https://github.com/shan-devx/p2p_uplug.git
cd p2p_uplug
```
2. **Build the project using CMake**
```bash
mkdir build
cd build
cmake ..
cmake --build .
```
3. **Allow LAN ports through firewall**
```bash
sudo firewall-cmd --add-port=60007/udp
sudo firewall-cmd --add-port=60009/tcp
```
- or whatever firewall you are using
4. **Run**
```bash
./p2p_uplug
```
- set password through which msg will be signed and user name will be assigned

# How to Test it in a single device (LINUX)
1. **Clone the repository**
```bash
git clone https://github.com/shan-devx/p2p_uplug.git
cd rlgame_engine
```
2. **Run demo.sh**
```bash
./demo.sh
```
3. **Build the project using CMake**
```bash
mkdir build
cd build
cmake ..
cmake --build .
```
4. **Make 2 folders and open them in 2 terminals**
```bash
mkdir folder1
mkdir folder2
```
5. **Run peers on virtual ports**
- folder1
```bash
sudo ip netns exec peer1 ../p2p_uplug
```
- folder2
```bash
sudo ip netns exec peer2 ../p2p_uplug
```

# Notes
- This compiled version is currently just a prototype
- The terminal formatting is bit awkward so blindly type message followed by password for it to work correctly
