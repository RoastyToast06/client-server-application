# COIS-4310H: TCP Client-Server Application

### Aiden Gomes (0801606)

---

## Overview

The application provides real-time text communication between clients connected to a common server implemented using C++. Once connected, clients can broadcast messages to all users or address an individual client using the respective message prefix. Clients can also enter custom commands to either view all currently connected clients or leave the server. The server currently supports 3 simultaneous clients, but it can be safely expanded as needed. The server uses custom packets organized as a data structure to exchange data between clients.

## Core Features

- Creating a TCP socket for the server program to continuously listen for incoming client connections
- Initializing a TCP socket for clients to join a bound server socket
- Send messages to other clients using a `destination::message` format
  - Messages to be broadcasted can be sent using the `all::` prefix
  - Messages to be sent to one specific user can be sent using the `username::` prefix with the recipient's username
- Clients can request the names of all available users using the `/who` command, or clients can leave the server by entering the `/bye` command
- Clients can simultaneously receive incoming messages from other users through a detached listening thread for concurrent operations
- Messages exchanged among clients can be validated by the server through a simple checksum implementation
- Messages exchanged among clients can also be encoded and decoded during transit to emulate a simple encryption/decryption implementation 

## Tech Stack

This program was implemented in C++ under the C++20 standard as it uses socket functions and initializers like `sockaddrin()`. As such, this program is also designed for POSIX-compatible environments like Linux and macOS.

## How to Run

1. Install a compiler with C++20 support
2. Compile the server & client programs (`g++ -std=c++20 -Wall server.cpp -o server` and `g++ -std=c++20 -Wall client.cpp -o client`)
    *Ensure header files are inside the same directory to avoid compilation errors
3. Run the server executable in one terminal session to continuously listen for client connections (`./server`)
4. Run the client executable in another terminal session to connect to the active server (`./client`)

## Example Usage

For example usage, please refer to [Sample1](./A3-server-clean.log), [Sample2](./A3-client1-clean.log), and [Sample3](./A3-client2-clean.log)
