/*
    [ Header: packer.hpp ]
    [ Aiden Gomes - 0801606 ] - Oct 2026

    This header file defines the Packet structure, which is used to represent a network packet in the application.
    For this assignment, the Packet structure is designed with these fields:
    - number: An integer representing the packet number for tracking and ordering.
    - version: An integer representing the version of the packet structure (e.g. 1 for Assignment 1).
    - source: A string representing the source of the packet (e.g. the username of the client sending the packet).
    - destination: A string representing the destination of the packet (e.g. the username of the client receiving the packet or "all" for broadcasting).
    - verb: A string representing the action or command associated with the packet (e.g. "send", "who", "bye").
    - data: A string representing the actual content or message being sent in the packet.
    The Packet structure is used to encapsulate the data being sent between clients and the server, allowing for structured communication and easier handling of messages in the application.

    [ Assignment 2: Checksum Implementation ]
    This header file has been updated to include a checksum implementation for data integrity.
    The Packet structures now includes:
    - checksum: An integer representing the checksum of the packet data, which is used to verify the integrity of the packet during transmission.

    [ Assignment 3: Message Ciphering Implementation ]
    This header file has been updated to include a message ciphering implementation for data security.
    The Packet structure now includes:
    - key: An integer representing the key used for encoding and decoding the packet data
*/

#pragma once             // Ensures the header file is compiled only once to prevent multiple definition errors

#include <string>        // Include for std::string class to handle string operations
#include <sstream>       // Include for std::ostringstream class to handle string stream operations
#include <sys/socket.h>  // Include for socket functions and constants

using namespace std;

struct Packet
{
    int number;              // Packet number for tracking and ordering
    int version = 3;         // Version of the packet structure (1 for A1, 2 for A2, 3 for A3) -> now upgraded for Assignment 3 with message ciphering implementation
    string source;           // Source can be the username of the client sending the packet
    string destination;      // Destination can be a specific username or "all" for broadcasting
    string verb;             // Verb can be "send", "who", "bye", etc. to indicate the action or command associated with the packet
    string data;             // Data can be the actual content or message being sent in the packet
    // int checksum;            // Checksum for data integrity verification (Commented out for Assignment 3, as the focus is on message ciphering implementation)
    int key;                 // Key for encoding and decoding the packet data
};

/*
    [ Function: sendAll ]

    This function sends all data in the provided buffer to the specified socket.
    It takes the socket descriptor, a pointer to the buffer, and the length of the data to be sent as parameters.
    The function returns true if all data is sent successfully, false otherwise.
*/
bool sendAll(int socket, const void* buffer, size_t length)
{
    // Cast the buffer to a const char* for sending data over the socket
    const char* data = static_cast<const char*>(buffer);

    // Loop until all data is sent
    while (length > 0)
    {
        ssize_t sent = send(socket, data, length, 0);
        if (sent <= 0) return false;

        data += sent;
        length -= sent;
    }

    return true;
}

/*
    [ Function: recvAll ]

    This function receives all data from the specified socket and stores it in the provided buffer.
    It takes the socket descriptor, a pointer to the buffer, and the length of the data to be received as parameters.
    The function returns true if all data is received successfully, false otherwise.
*/
bool recvAll(int socket, void* buffer, size_t length)
{
    // Cast the buffer to a char* for receiving data from the socket
    char* data = static_cast<char*>(buffer);

    // Loop until all data is received
    while (length > 0)
    {
        ssize_t received = recv(socket, data, length, 0);
        if (received <= 0) return false;

        data += received;
        length -= received;
    }

    return true;
}

/*
    [ Function: sendPacket ]

    This function sends a Packet structure to the specified socket.
    It takes the socket descriptor and a reference to the Packet structure as parameters.
    The function serializes the Packet structure into a string format and sends it using the sendAll function.
    The function returns true if the packet is sent successfully, false otherwise.
*/
bool sendPacket(int socket, const Packet& packet)
{
    // Serialize the Packet structure into a string format
    ostringstream stream;
    stream << "PACKET: " << packet.number << "\n"
           << "VERSION: " << packet.version << "\n"
           << "SOURCE: " << packet.source << "\n"
           << "DESTINATION: " << packet.destination << "\n"
           << "VERB: " << packet.verb << "\n"
           << "DATA-LENGTH: " << packet.data.size() << "\n"
        //    << "CHECKSUM: " << packet.checksum << "\n\n"; // Include checksum in the serialized packet
           << "KEY: " << packet.key << "\n\n"; // Include key in the serialized packet for encoding/decoding

    // Create a format for the packet header + payload to be sent over the socket
    string packetHeader = stream.str();
    string packetPayload = packetHeader + packet.data;
    
    // A successful send operation requires both the header and payload to be sent, so we return true only if both sendAll calls are successful
    return sendAll(socket, packetHeader.data(), packetHeader.size()) && sendAll(socket, packet.data.data(), packet.data.size());
}

/*
    [ Function: recvPacket ]

    This function receives a Packet structure from the specified socket.
    It takes the socket descriptor and a reference to the Packet structure as parameters.
    The function receives the packet data using the recvAll function and deserializes it into the Packet structure.
    The function returns true if the packet is received successfully, false otherwise.
*/
bool recvPacket(int socket, Packet& packet)
{
    // Receive the packet header into a string buffer
    string headerBuffer;
    char ch;
    string lineTerminator = "\n\n"; // Define the line terminator for the packet header

    // Read the packet header character by character until the line terminator is reached
    while (true)
    {
        ssize_t bytesRead = recv(socket, &ch, 1, 0);
        if (bytesRead <= 0) return false; // Return false if an error occurs or the connection is closed

        headerBuffer += ch; // Append the received character to the header buffer

        // If we reached the line terminator, break the loop to stop reading the header
        if (headerBuffer.size() >= 2 && headerBuffer[headerBuffer.size() - 2] == '\n' && headerBuffer[headerBuffer.size() - 1] == '\n')
            break;
    }

    // Create an input string stream to parse the received header data
    istringstream stream(headerBuffer);
    string line;
    size_t dataLength = 0; // Variable to store the length of the packet data

    // Read each line of the packet header and extract the corresponding fields for the Packet structure
    while (getline(stream, line))
    {
        size_t delimiter = line.find(':');
        if (delimiter == string::npos) continue; // Skip lines without a colon delimiter

        string key = line.substr(0, delimiter); // Extract the key (field name) from the line
        string value = line.substr(delimiter + 1); // Skip the space after the colon

        if (!key.empty() && key[key.length() - 1] == ' ') key.erase(key.length() - 1);  // Remove trailing space from key
        if (!value.empty() && value[0] == ' ') value.erase(0, 1);                       // Remove leading space from value

        // Extract corresponding fields for the Packet structure based on the key-value pairs in the header
        if (key == "PACKET") packet.number = stoi(value);
        else if (key == "VERSION") packet.version = stoi(value);
        else if (key == "SOURCE") packet.source = value;
        else if (key == "DESTINATION") packet.destination = value;  
        else if (key == "VERB") packet.verb = value;                
        else if (key == "DATA-LENGTH") dataLength = stoul(value);   
        // else if (key == "CHECKSUM") packet.checksum = stoi(value);
        else if (key == "KEY") packet.key = stoi(value);
    }

    // Resize the packet data string to accommodate the expected data length
    packet.data.resize(dataLength);

    // Receive the actual packet data from the socket using the recvAll function
    return recvAll(socket, packet.data.data(), dataLength);
}
