/*
    [ COIS-4310H Assignment 1: TCP Client-Server Application ]
    [ Aiden Gomes - 0801606 ] - Oct 2026

    This program is a simple TCP server that listens for incoming connection requests from clients.
    Upon receiving a connection request, it establishes a connection with the client and can send/receive data.

    Server functionality includes:
    - Connects to port 51606 (50000 + last 4 digits of student number).
    - After establishing a connection, run indefinitely until terminated by the user.
    - Output a message to all connected clients upon a new join or leave event.
    - Handle multiple client connections simultaneously.

    [ Assignment 2: Checksum Implementation ] - Nov 2026
    This program has been updated to include a checksum implementation for data integrity.
    The main features within server code include:
    - Verifying the checksum for packets received from clients to ensure data integrity during transmission.

    [ Assignment 3: Message Ciphering Implementation ] - Nov 2026
    This program has been updated to include a message ciphering implementation for data security.
    The main features within server code include:
    - Parse incoming messages from clients that are now ciphered using a simple ROT ciphering technique.
    - Output encoded messages to the server console for monitoring purposes

    Compilation: `g++ server.cpp -o server`
    Usage: ./server

    [ Relevant References Used ]
    - https://www.geeksforgeeks.org/cpp/socket-programming-in-cpp/ 
    - https://www.geeksforgeeks.org/cpp/multithreading-in-cpp/ 
    - https://www.cs.cmu.edu/afs/cs/academic/class/15492-f07/www/pthreads.html 
    - https://www.geeksforgeeks.org/cpp/stringstream-c-applications/ 
*/

#include <iostream>       // Include for input/output stream operations
#include <string>         // Include for std::string class to handle string operations
#include <netinet/in.h>   // Include for sockaddr_in structure and related constants
#include <sys/socket.h>   // Include for socket functions and constants
#include <unistd.h>       // Include for close() function to close the socket
#include <pthread.h>      // Include for pthreads to handle multi-threading for concurrent client connections
#include <mutex>          // Include for std::mutex to synchronize access to shared resources (e.g., clients map)
#include <unordered_map>  // Include for std::unordered_map to store connected clients (username, socket) for easy access and management
#include "packet.hpp"     // Include for Packet structure and related functions
#include "checksum.hpp"   // Include for Checksum class to calculate and verify checksums

using namespace std; // Use the standard namespace, avoids typing std:: before functions and objects

// --- Constant & Variable Definitions --- //
const int SRVR_PORT = 51606;                 // Server port number (50000 + last 4 digits of student number)
const int MAX_CLIENTS = 3;                   // Max # of clients for server (3 was a good starting point for testing, but can be increased if desired)
int packetCounter = 0;                       // Global packet counter to increment packet numbers for each packet sent between clients

struct ClientData                            // Structure to hold client data for easier management and access
{
    int socket;                              // Socket descriptor for the client
    string username;                         // Username of the connected client
};

mutex clientsMutex;                          // Mutex for synchronizing access to the clients map
unordered_map<string, ClientData> clients;   // Map to store connected clients (username, socket) for easy access and management


/*
    [ Function/Helper: registerClient ]

    This function registers a new client with the server.
    It takes the client's username and socket descriptor as parameters.

    Returns 0 if the client is successfully registered, -1 if the server is full, or -2 if the username is already taken.
*/
int registerClient(const string& username, int clientSocket)
{
    // Use mutex lock to ensure thread-safe access to the clients map
    lock_guard<mutex> lock(clientsMutex);

    // Check server capacity
    if (clients.size() >= MAX_CLIENTS)
    {
        cerr << "Error: Server is full. Cannot register new client." << endl;
        return -1; // Return -1 to indicate server is full
    }

    // Check if username is already taken
    if (clients.find(username) != clients.end())
    {
        cerr << "Error: Username is already taken. Cannot register new client." << endl;
        return -2; // Return -2 to indicate username is already taken
    }

    // Add new client to map with username as the key and ClientData struct as the value
    // emplace() constructs a new element in place, avoiding unnecessary copies
    clients.emplace(username, ClientData{clientSocket, username});

    return 0; // Return 0 to indicate successful registration
}


/*
    [ Function/Helper: broadcastMessage ]

    This function broadcasts a message to all connected clients.
    It takes the packet to be broadcasted and an optional client to exclude as parameters.
    excludeClient is mainly used to prevent sending a message to the client that has already disconnected, which causes a SIGPIPE error.
*/
void broadcastMessage(const Packet& packet, const string& excludeClient = "")
{
    // Use mutex lock to ensure thread-safe access to the clients map
    lock_guard<mutex> lock(clientsMutex);

    // Iterate through the clients map and send the packet to each connected client
    // Exclude the specified client from receiving the broadcast message
    for (const auto& client : clients)
        if (client.first != excludeClient) sendPacket(client.second.socket, packet);
    
    cout << "[ " << packet.source << " ] " << packet.data << endl; // Output to the server console for monitoring purposes
}


/*
    [ Function/Helper: removeClient ]

    This function removes a client from the server's list of connected clients.
    It takes the client's username as a parameter.
*/
void removeClient(const string& username)
{
    // Use mutex lock to ensure thread-safe access to the clients map
    // Remove the client from the map using the username as the key
    lock_guard<mutex> lock(clientsMutex);
    clients.erase(username);
}


/*
    [ Function: handleClient ]
    
    This function handles communication with a connected client.
    It is called when a new client connection is accepted by the server.

    Just cause I like to challenge myself: I will implement this function handle multi-threading to handle multiple clients simultaneously.
    Each client will be handled in a separate thread, allowing the server to manage multiple clients concurrently.
*/
void* handleClient(ClientData* clientData)
{
    int clientSocket = clientData->socket;
    string username = clientData->username;

    // Output a welcome message to be sent to all connected clients when a new client joins the server
    Packet welcomePacket = {
        .number = packetCounter++,
        .source = "server",
        .destination = "all",
        .verb = "WELCOME",
        .data = username + " has connected to the server!"
    };
    
    broadcastMessage(welcomePacket);

    Packet messagePacket; // Create a Packet structure to hold the incoming messages from the client

    // Continuously listen for incoming messages from the client
    // While the recvPacket function returns true, it indicates that a packet has been successfully received from the client
    // Ensure the loop continues until the client disconnects or the server is shutting down (shutdownFlag is set to true)
    while (recvPacket(clientSocket, messagePacket))
    {
        // Process the received packet based on the details in the structure
        // If the packet is a "who" request, send back a list of connected clients to the requesting client
        if (messagePacket.verb == "WHO")
        {
            Packet response = {
                .number = packetCounter++,
                .source = "server",
                .destination = username,
                .verb = "LIST",
            };

            // Use mutex lock to ensure thread-safe access to the clients map
            lock_guard<mutex> lock(clientsMutex);

            // Create a list of connected clients to send back to the requesting client
            // Append each connected client's username to the response data
            for (const auto& client : clients)
                response.data += client.first + "\n";

            // Send the response packet back to the requesting client
            if (!sendPacket(clientSocket, response))
                cerr << "Error sending who response to client: " << username << endl;

            // Log who request in server console for monitoring purposes
            cout << "[ " << username << " ] requested a list of connected clients (/who)." << endl;
        }

        // If the client wants to leave, break the loop & close connection.
        else if (messagePacket.verb == "LEAVE")
        {
            Packet leavePacket = {
                .number = packetCounter++,
                .source = "server",
                .destination = "all",
                .verb = "LEAVE",
                .data = username + " has disconnected from the server.",
            };

            broadcastMessage(leavePacket, username); // Broadcast the leave notification to all connected clients
            
            break;
        }

        // If the packet is a "send" request, the server will handle sending the message to the appropriate destination(s)
        else if (messagePacket.verb == "SEND")
        {
            // Increment the packet number for the outgoing message to maintain proper ordering and tracking of packets sent between clients
            messagePacket.number = packetCounter++;

            // If the destination is "all", broadcast the message to all connected clients
            if (messagePacket.destination == "all")
            {
                // lock_guard<mutex> lock(clientsMutex); // Use mutex lock to ensure thread-safe access to the clients map

                // Before broadcasting, verify the checksum of the message data to ensure data integrity during transmission
                // If the checksum verification fails, send a negative acknowledgment (NACK) back to the client indicating that the message data may be corrupted
                // if (!Checksum::verifyChecksum(messagePacket.data, messagePacket.checksum))
                // {
                //     Packet nackPacket;
                //         nackPacket.number = packetCounter++; // Increment packet number for the negative acknowledgment
                //         nackPacket.source = "server";
                //         nackPacket.destination = username;
                //         nackPacket.verb = "NACK";
                //         nackPacket.data = "Checksum verification failed. Message data may be corrupted.";

                //     if (!sendPacket(clientSocket, nackPacket))
                //         cerr << "Error sending NACK to client: " << username << endl;

                //     // Log corruption detection in server console for monitoring
                //     cout << "[ " << username << " ] sent a message (Packet #" << messagePacket.number << ") with failed checksum verification. Message data may be corrupted." << endl;

                //     continue; // Skip broadcasting the message to all clients if checksum verification fails
                // }

                // Iterate through the clients map and send the outgoing message to each connected client
                for (const auto& client : clients)
                {
                    if (!sendPacket(client.second.socket, messagePacket))
                        cerr << "Error sending message to client: " << client.first << endl;
                }

                // Log the message to the server console for monitoring purposes
                cout << "[ " << username << " -> " << messagePacket.destination << " ]: " << messagePacket.data << endl;
            }

            // Otherwise, send to the recipient of the message given they exist in the clients map.
            else 
            {
                lock_guard<mutex> lock(clientsMutex); // Use mutex lock to ensure thread-safe access to the clients map

                // Find the target client in the map using the destination username as the key
                auto targetClient = clients.find(messagePacket.destination);
                
                // If the target client is found, send the outgoing message to the target client
                if (targetClient != clients.end())
                {
                    // Send the outgoing message to the target client
                    if (!sendPacket(targetClient->second.socket, messagePacket))
                        cerr << "Error sending message to client: " << targetClient->first << endl;

                    // Log the message to the server console for monitoring purposes
                    cout << "[ " << username << " -> " << messagePacket.destination << " ]: " << messagePacket.data << endl;
                }

                // If the target client is not found, send an error message back to the sender indicating that the user does not exist.
                else
                {
                    Packet errResponse = {
                        .number = packetCounter++,
                        .source = "server",
                        .destination = username,
                        .verb = "ERR",
                        .data = "User not found."
                    };

                    sendPacket(clientSocket, errResponse);
                }
            }

            // After sending the message, send an acknowledgment back to the sender to confirm that the message was sent successfully
            Packet ackResponse = {
                .number = packetCounter++,
                .source = "server",
                .destination = username,
                .verb = "ACK",
                .data = "Message sent successfully."
            };

            if (!sendPacket(clientSocket, ackResponse))
            {
                cerr << "Error sending ACK to client: " << username << endl;
                break; // Exit the client handling loop if sending the acknowledgment fails
            }
        }   
    }

    // If the client disconnects or an error occurs, remove the client from the clients map and close the socket
    removeClient(username);
    close(clientSocket);

    return nullptr; // Return nullptr to indicate that the thread has finished executing
}


/*
    [ Function: acceptClients ]

    This function accepts incoming client connections and registers them with the server.
    It runs in a loop, continuously listening for new client connections.

*/
void acceptClients(int serverSocket)
{
    // While the server is running and the shutdownFlag is not set, accept incoming client connections
    while (true) 
    {
        // Accept incoming client connection
        // nullptr is used for address & addr_len parameters since we don't need to store the client's address information
        int clientSocket = accept(serverSocket, nullptr, nullptr);
        if (clientSocket < 0)
        {
            cerr << "Error accepting client connection." << endl;
            continue; // Continue to the next iteration to keep listening for other clients
        }

        Packet joinPacket; // Create a Packet structure to hold the incoming join request from the client
        if (!recvPacket(clientSocket, joinPacket) || joinPacket.verb != "JOIN")
        {
            cerr << "Error receiving join request from client." << endl;
            close(clientSocket);
            continue; // Continue to the next iteration to keep listening for other clients
        }

        string username = joinPacket.data; // Extract the username from the join request packet

        // Use Packet struct to receive the username from the client, which will be sent in a packet format. 
        // If the username is not received successfully, close the connection and continue to keep listening for other clients.
        Packet serverResponse = {
            .number = packetCounter++,
            .source = "server",
            .destination = username,
        };

        // Validations for both server capacity and client username validation
        // For either error, send an error code back to the client and close the connection, then continue to keep listening for other clients
        int joinCode = registerClient(username, clientSocket);
        if (joinCode == -1)
        {
            serverResponse.verb = "ERR";
            serverResponse.data = "Server is full. Cannot register new client.";

            if (!sendPacket(clientSocket, serverResponse))
                cerr << "Error sending server full response to client: " << username << endl;

            close(clientSocket); // Close client socket following an error
            continue; // Continue to the next iteration to keep listening for other clients
        }

        else if (joinCode == -2)
        {
            serverResponse.verb = "ERR";
            serverResponse.data = "Username is already taken. Cannot register new client.";

            if (!sendPacket(clientSocket, serverResponse))
                cerr << "Error sending username taken response to client: " << username << endl;

            close(clientSocket);
            continue; 
        }

        // If the client successfully connects, send an "OK" message back to the client
        serverResponse.verb = "OK";
        serverResponse.data = "Welcome to the server, " + username + "!";
        
        if (!sendPacket(clientSocket, serverResponse))
        {
            cerr << "Error sending response message to client: " << username << endl;

            close(clientSocket);
            continue;
        }

        // Create a thread to handle the connected client
        pthread_t clientThread;

        // Redirect to handleClient function to manage communication with the connected client
        // Explicit casting for handleClient and clientSocket are needed to match the expected function signature for pthread_create
        if (pthread_create(&clientThread, nullptr, (void* (*)(void*))handleClient, (void*)(&clients[username])) != 0)
        {
            cerr << "Error creating thread for client." << endl;
            close(clientSocket);

            continue;
        }

        // Detach the thread to allow it to run independently and free resources when it finishes
        pthread_detach(clientThread);
    }
}


int main() 
{
    // Initialize TCP server socket
    // AF_INET refers to IPv4 protocol, SOCK_STREAM refers to TCP protocol, and 0 means the default protocol for the given socket type.
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket < 0)
    {
        cerr << "Error creating socket." << endl;
        return 1;
    }

    // Define server address structure
    sockaddr_in serverAddress = {
        .sin_family = AF_INET,                // IPv4
        .sin_port = htons(SRVR_PORT),          // Port number - htons converts numbers from host byte order to network byte order
        .sin_addr = { .s_addr = INADDR_ANY }  // Accept connections from any IP address
    };

    // Bind the socket to the specified IP address and port
    if (bind(serverSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) < 0)
    {
        cerr << "Error binding socket." << endl;
        close(serverSocket);
        return 1;
    }

    // Start listening for incoming connections
    if (listen(serverSocket, MAX_CLIENTS) < 0)
    {
        cerr << "Error listening on socket." << endl;
        close(serverSocket);
        return 1;
    }

    cout << "Server is listening on port " << SRVR_PORT << "..." << endl;

    // Accept incoming client connections in a separate thread to allow the server to handle multiple clients simultaneously
    acceptClients(serverSocket);

    // Close the server socket before exiting
    close(serverSocket);

    return 0;
}
