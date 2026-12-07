/*
    [ COIS-4310H Assignment 1: TCP Client-Server Environment ]
    [ Aiden Gomes - 0801606 ] - Oct 2026

    This program is a simple TCP client chat application that connects to a TCP server and allows the user to send and receive messages.
    Once a user is connected to the server, they can send messages to the server and receive messages from other connected clients.

    Program functionality includes:
    - Connects to a TCP server running at port 51606 (50000 + last 4 digits of student number).
    - Send messages to connected clients using "destination::message" format.
        - E.g. "all::Hello everyone!" will send "Hello everyone!" to all connected clients.
        - E.g. "client_username::Hello!" will send "Hello!" to the client with the specified username.
    - Request all connected clients from the server via "/who" command.
    - Remain connected to the server until the user prompts "/bye" to exit.

    [ Assignment 2: Checksum Implementation ] - Nov 2026
    This program has been updated to include a checksum implementation for data integrity.
    The main features within client code include:
    - Calculate a checksum for packets sent between the client and the server (messages with the all:: prefix).
    - Randomly corrupt packets for testing purposes, and the checksum will be used to detect these corruptions.

    [ Assignment 3: Message Ciphering Implementation ] - Nov 2026
    This program has been updated to include a message ciphering implementation for data security.
    The main features within client code include:
    - Encode messages sent using a custom ciphering technique involving shifting ASCII character values
    - Decode messages received using the same custom ciphering technique 

    Compilation: `g++ client.cpp -o client` 
    Usage: ./client <username>
    NOTE: If no username is provided, the program will prompt the user to enter a username before connecting to the server.

    [ Relevant References Used ]
    - https://www.geeksforgeeks.org/cpp/socket-programming-in-cpp/ 
    - https://www.geeksforgeeks.org/cpp/multithreading-in-cpp/ 
    - https://www.cs.cmu.edu/afs/cs/academic/class/15492-f07/www/pthreads.html 
    - https://www.geeksforgeeks.org/cpp/stringstream-c-applications/ 
*/

#include <iostream>       // Include for input/output stream operations
#include <netinet/in.h>   // Include for sockaddr_in structure and related constants
#include <sys/socket.h>   // Include for socket functions and constants
#include <unistd.h>       // Include for close() function to close the socket
#include <thread>         // Include for std::thread to handle concurrent message receiving
#include <unordered_map>  // Include for std::unordered_map to store pending packets for retry purposes
#include <mutex>          // Include for std::mutex to synchronize access to shared resources (e.g., pendingPackets map)
#include "packet.hpp"     // Include for Packet structure and related functions
#include "checksum.hpp"   // Include for Checksum class to calculate and verify checksums
#include "encoding.hpp"   // Include for Encoding class to encode and decode messages for data security

using namespace std;  // Use the standard namespace, avoids typing std:: before functions and objects

// -- Constant & Variable Definitions -- //
const int SVR_PORT = 51606;                       // Port number to be used for app (50000 + last 4 digits of student number)

struct PendingPacket                              // Struct for holding a packet before corruption for retry purposes
{
    Packet packet;                                // Packet structure to hold the packet data
    int retryCount;                               // Count of how many times the packet has been retried for sending
};

mutex pendingMutex;                               // Mutex lock for pendingPackets map to keep data synchronized
unordered_map<int, PendingPacket> pendingPackets; // Map to store pending packets for retry purposes, with the socket descriptor as the key

/*
    [ Function/Helper: validateUsername ]

    This function validates the provided username to ensure it meets the criteria for a valid username.
    For this program, there are only 2 conditions for a valid username:
    - Not be empty.
    - Can't be a reserved command ("/who" or "/bye").
*/
bool validateUsername(const string& username)
{
    if (username.empty()) return false;

    if (username == "/who" || username == "/bye") return false;

    return true;
}

/*
    [ Function/Helper: validateConnection ]

    This function validates the server connection by checking the server's response message after sending the username.
    It takes the server's response message as a parameter and returns true if the connection is valid, false otherwise.

    The server's response message can be one of the following:
    - "ERR server_full": The server is full and cannot accept new connections.
    - "ERR username_taken": The provided username is already taken by another client.
    - "OK": The connection is valid and the client can proceed.

    Returns true if the connection is valid, false otherwise.
*/
bool validateConnection(const string& serverResponse)
{
    if (serverResponse.rfind("ERR server_full", 0) == 0)
    {
        cerr << "Error: Server is full. Please try again later." << endl;
        return false;
    }

    else if (serverResponse.rfind("ERR username_taken", 0) == 0)
    {
        cerr << "Error: Username already taken. Please choose a different username." << endl;
        return false;
    }

    return true;
}

/*
    [ Function/Helper: welcomeClient ]

    This function sends an automated welcome message to the client upon successful connection to the server.
*/
void welcomeClient(string username)
{
    string message = "Welcome to the chat, " + username + "! You are now connected to the server.\n"
                     "Send messages to all clients by using the format 'all::message'.\n"
                     "Send messages to specific clients by using the format 'username::message'.\n"
                     "To see a list of connected clients, type '/who'.\n"
                     "To exit the chat, type '/bye'.\n\n";


    cout << message;
}


/*
    [ Function: promptClient ]

    This function prompts the client for input and sends the input to the server.
    It continuously listens for user input and sends the input to the server until the user enters "/bye" to disconnect.
    At the same time, it also continuously listens for incoming messages from the server and outputs them to the console.
    It takes the client's socket descriptor as a parameter.
*/
void promptClient(int clientSocket, const string username)
{
    string message;
    int counter = 1; // Counter to increment packet numbers for each message sent by the client (1 already sent to server for username)

    while (true)
    {
        // Prompt the user for input
        // Flush is used to ensure the prompt displays without waiting for a newline character, allowing the user to see the prompt immediately.
        cout << "> " << flush;

        // Ensure that the input is read correctly and handle any errors that may occur during input reading
        if (!getline(cin, message))
        {
            cerr << "Error reading input." << endl;
            break;
        }

        if (message.empty()) continue; // Skip empty messages

        // Initialize a Packet struct to hold the outgoing message details
        Packet messagePacket = {
            .source = username,
            .data = message,
        };

        // Pay attention to the first character of the message to determine command or message
        switch (message[0])
        {
            case '/':
                // Handle commands (mainly just the two)
                // Disconnect from server if "/bye" is entered, or request a list of connected clients if "/who" is entered
                if (message == "/bye")
                {
                    // We can ignore packet number incrementing for the leave message, as the client won't be sending any more after this one
                    messagePacket.destination = "server";
                    messagePacket.verb = "LEAVE";
                }

                else if (message == "/who")
                {
                    messagePacket.number = counter++; // Increment packet number for each message sent by the client
                    messagePacket.destination = "server";
                    messagePacket.verb = "WHO";
                }

                else cout << "Unknown command. Please use '/who' to see connected clients or '/bye' to disconnect." << endl;

                break;

            default:
                // Send the message to whoever the client wants to send it to, based on the "destination::message" format
                size_t delimiter = message.find("::");

                // If the delimiter is not found, the message format is invalid, and the user is prompted to use the correct format.
                if (delimiter == string::npos)
                {
                    cout << "Invalid message format. Please use 'destination::message' to send messages." << endl;
                    continue;
                }

                // Extract the destination and message content from the input message based on the delimiter position
                messagePacket.destination = message.substr(0, delimiter);
                messagePacket.verb = "SEND";
                messagePacket.data = message.substr(delimiter + 2); // Skip the "::" delimiter to get the actual message content

                messagePacket.number = counter++; // Increment packet number for each message sent by the client

                // Call the Encoding class to encode the message data before sending it to the server for data security
                // The key is randomly generated between 32-126 for each message to ensure that the encoding is unique for each message sent
                messagePacket.key = (rand() % 126) + 32;
                messagePacket.data = Encoding::encodeMssg(messagePacket.data, messagePacket.key);

                // (For Assignment 3, I'm commenting out the checksum implementation to avoid corruptions for testing purposes, as the focus is on message ciphering implementation)

                // Calculate the checksum for the message data to ensure data integrity during transmission
                // messagePacket.checksum = Checksum::calculateChecksum(messagePacket.data);
 
                // Save original packet to PendingPacket to keep record in case of failure
                // PendingPacket pending = {
                    // .packet = messagePacket,
                    // .retryCount = 0
                // };

                // pendingPackets[clientSocket] = pending;

                // Randomly corrupt the message data for testing purposes (25% chance of corruption OR every 6th message sent)
                // Mainly just changing the first character of the message to a different character to simulate corruption (different ASCII values -> different sum)
                // (4 & 6 chosen cause they're not too frequent, plus hearing IPv4 and IPv6 made me think of 4 & 6 as a fun little easter egg)
                // if (rand() % 4 == 0 || messagePacket.number % 6 == 0)
                // {
                //     messagePacket.data[0] = (messagePacket.data[0] == '?') ? '!' : '?';
                //     cout << "\nNote: The message has been randomly corrupted for testing purposes." << endl;
                // }

                break;
        }

        if (!sendPacket(clientSocket, messagePacket))
        {
            cerr << "Error sending message to server." << endl;
            break;
        }

        if (messagePacket.verb == "LEAVE")
        {
            cout << "You're disconnected from the server. Goodbye!" << endl;
            break;
        }
    }
}


/*
    [ Function/Helper: retryMessage ]

    This function handles a retry mechanism for messages that fail checksum verification.
    It takes the client's socket descriptor, the original message packet, and an optional retry count as parameters.
    Retrys are limited to a max of 3 attempts to prevent infinite loops in case of persistent failures.
    If the retry count exceeds 3, the function will output an error message and terminate the retry attempts for that message.
*/
void retryMessage(int clientSocket, PendingPacket& pending)
{
    if (pending.retryCount >= 3)
    {
        cerr << "Error: Maximum retry attempts reached for message. Please try again later." << endl;
        return;
    }

    pending.retryCount++;

    cout << "Retrying message to server (Attempt " << pending.retryCount << "/3)." << endl;

    // Resend the original message packet to the server
    if (!sendPacket(clientSocket, pending.packet))
    {
        cerr << "Error retrying message to server." << endl;
        return;
    }
}


/*
    [ Function/Helper: receiveMessages ]

    This function continuously listens for incoming messages from the server and outputs them to the client's console.
    It takes the client's socket descriptor as a parameter.
    The functions runs independently from the promptClient function using threads to allow simultaneous sending and receiving of messages.
*/
void receiveMessages(int clientSocket)
{
    Packet messagePacket; // Create a Packet structure to hold the incoming messages from the server

    // Continuously listen for incoming messages from the server
    // Each packet received from the server is processed based on the details in the structure
    while (recvPacket(clientSocket, messagePacket))
    {
        if (messagePacket.verb == "LIST")
            cout << "[ " << messagePacket.source << " ] Connected clients:\n" << messagePacket.data << endl;

        else if (messagePacket.verb == "ERR")
            cout << "[ " << messagePacket.source << " ] Error: " << messagePacket.data << endl;

        else if (messagePacket.verb == "ACK")
        {
            // If the server sends back an ACK, we can remove the original message from the pendingPackets map
            if (pendingPackets.find(clientSocket) != pendingPackets.end())
            {
                lock_guard<mutex> lock(pendingMutex); // Lock the mutex to ensure thread-safe access to the pendingPackets map
                pendingPackets.erase(clientSocket);   // Remove the original message from the pendingPackets map
            }

            cout << "[ " << messagePacket.source << " ] Acknowledged Packet: " << messagePacket.data << endl;
        }

        // If the server sends a NACK (Negative Acknowledgment) response, the sending message failed checksum verification
        else if (messagePacket.verb == "NACK")
        {
            // First lock the mutex to ensure thread-safe access to the pendingPackets map
            lock_guard<mutex> lock(pendingMutex);

            // Get original message from PendingPacket structure to retry sending the message
            auto packetToRetry = pendingPackets.find(clientSocket);

            // If the original message is found in the map, retry sending the message to the server
            if (packetToRetry != pendingPackets.end())
                retryMessage(clientSocket, packetToRetry->second);

            else cout << "[ " << messagePacket.source << " ] Error: No pending packet found for retry." << endl;
        }

        // All other messages are expected to be normal messages from other clients (aka SEND), which require decoding before printing
        // The key will be the same generated key used to encode the message before sending, which is included in the packet structure for decoding
        else
        {
            string decodedMessage = Encoding::decodeMssg(messagePacket.data, messagePacket.key);
            cout << "[ " << messagePacket.source << " ] " << decodedMessage << endl;
        }


        cout << "> " << flush; // Prompt the user for input after displaying the incoming message
    }
}

int main(int argc, char *argv[])
{
    // Take the username from the command line argument if provided, otherwise prompt the user to enter a username
    string username = (argc > 1) ? argv[1] : "";

    if (username.empty())
    {
        cout << "Please enter a username: ";
        getline(cin, username);

        // Extra validation to ensure the username is not empty again
        if (username.empty())
        {
            cerr << "Error: Please provide a valid username." << endl;
            return 1;
        }
    }

    // Validate the username to ensure it meets the criteria for a valid username
    if (!validateUsername(username))
    {
        cerr << "Error: Invalid username. Please choose a valid username." << endl;
        return 1;
    }

    // Initialize TCP client socket
    // AF_INET refers to IPv4 protocol, SOCK_STREAM refers to TCP protocol, and 0 means the default protocol for the given socket type.
    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (clientSocket < 0)
    {
        cerr << "Error creating socket." << endl;
        return 1;
    }

    // Define server address structure
    sockaddr_in serverAddress = {
        .sin_family = AF_INET,
        .sin_port = htons(SVR_PORT),
        .sin_addr = { .s_addr = INADDR_ANY }
    };

    // Connect to the server
    if (connect(clientSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) < 0)
    {
        cerr << "Error connecting to server." << endl;
        close(clientSocket);

        return 1;
    }

    // Automatically send the server the client's username to generate a welcome message for the client
    // Using the Packet struct, we can create a packet to send the username to the server, which will then generate a welcome message for the client.
    Packet helloPacket;
        helloPacket.number = 1; // First packet sent to the server, so we can set the packet number to 1
        helloPacket.source = username;
        helloPacket.destination = "server";
        helloPacket.verb = "JOIN";
        helloPacket.data = username;

    // Send the packet to the server using the sendPacket function, which will serialize the packet and send it over the socket
    if (!sendPacket(clientSocket, helloPacket))
    {
        cerr << "Error sending username to server." << endl;
        close(clientSocket);

        return 1;
    }

    // Using the Packet struct, we can receive a packet from the server, which will contain the appropriate error message or welcome message for the client.
    Packet responsePacket;
    if (!recvPacket(clientSocket, responsePacket))
    {
        cerr << "Error receiving response from server." << endl;
        close(clientSocket);

        return 1;
    }
    else if (responsePacket.verb == "ERR")
    {
        cerr << responsePacket.data << endl;
        close(clientSocket);

        return 1;
    }

    // If there are no errors, the client receives a welcome message from the server and outputs it to the console.
    // Also start the promptClient function to continuously listen for user input and send messages to the server
    welcomeClient(username);

    // Create a thread to handle receiving messages from the server
    thread receivingThread(receiveMessages, clientSocket);

    promptClient(clientSocket, username);
    
    // Wait for the receiveMessages thread to finish before closing the socket and exiting the program
    shutdown(clientSocket, SHUT_RDWR);
    if (receivingThread.joinable()) receivingThread.join();

    close(clientSocket);


    return 0;
}