#!/bin/bash
set -e

sudo ip netns add peer1
sudo ip netns add peer2

sudo ip link add veth1 type veth peer name veth2
sudo ip link set veth1 netns peer1
sudo ip link set veth2 netns peer2

sudo ip -n peer1 addr add 10.10.0.1/24 brd 10.10.0.255 dev veth1
sudo ip -n peer2 addr add 10.10.0.2/24 brd 10.10.0.255 dev veth2

sudo ip -n peer1 link set lo up
sudo ip -n peer2 link set lo up
sudo ip -n peer1 link set veth1 up
sudo ip -n peer2 link set veth2 up

# or now this is required
sudo ip -n peer1 route add 255.255.255.255/32 dev veth1
sudo ip -n peer2 route add 255.255.255.255/32 dev veth2
