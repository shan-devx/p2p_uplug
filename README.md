# p2p_uplug
A C++ and Python library for peer to peer payload transfer and synchronization(over LAN for now)

<img width="1339" height="740" alt="image" src="https://github.com/user-attachments/assets/c3bc21a6-6b4b-4276-b7b1-6302da10f97d" />

# Supported platforms
- Linux

# Dependencies
- Cmake (v3.14+)
- C++20 compatible compiler
- Boost.asio library
- libsodium library

# Building and Installing on linux
- **Clone the repository**
```bash
git clone https://github.com/shan-devx/p2p_uplug.git
cd p2p_uplug
```
## cpp library
- **Build**
```bash
cmake -B build
cmake --build build
```
## python library
- Install
```bash
python -m venv .venv
source .venv/bin/activate
python -m pip install .
```

# Testing on linux
1. **Run demo.sh**
```bash
./demo.sh
```
2. **Build the project using CMake**
```bash
cmake -B build
cd build
cmake --build .
```
3. **Make 2 folders and open them in 2 terminals**
```bash
mkdir folder1
mkdir folder2
```
4. **Run peers on virtual ports(configured by demo.sh)**
- folder1
```bash
sudo ip netns exec peer1 ../p2p_uplug
```
- folder2
```bash
sudo ip netns exec peer2 ../p2p_uplug
```
- test
5. **Remove virtual ip addresses**
```bash
sudo ip netns del peer1
sudo ip netns del peer2
```

# Usage 
- refer example/

# Notes
## Firewall
- Allow LAN ports through firewall
```bash
sudo firewall-cmd --add-port=60007/udp # introducer port
sudo firewall-cmd --add-port=60009/tcp # pipe port (for sending payload)
```
- or whatever firewall you are using
