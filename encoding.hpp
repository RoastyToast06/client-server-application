/*
    [ COIS-4310H Assignment 3: Message Ciphering Implementation ]
    [ Aiden Gomes - 0801606 ] - Nov 2026

    This header file defines the Encoding class, which is used to encode and decode messages for data security in the application.
    For the purposes of this assignment, the Encoding class is designed to:
        - Encode messages sent using a custom ciphering technique involving shifting ASCII character values
            - Shifting ASCII values was chosen instead of ROT13 because it allows for changing other characters like numbers & symbols as opposed to just letters
        - Decode messages received using the same custom ciphering technique
    The Encoding class is used to ensure that data sent between a client & the server are secure and maintain data integrity during transmission.
    This also ensures that the server can monitor the messages being sent and received without exposing the actual content of the messages to any potential eavesdroppers.

    [ Relevant References Used ]
    - https://www.geeksforgeeks.org/dsa/ascii-table/
    - https://www.geeksforgeeks.org/c/unsigned-char-in-c-with-examples/ 
*/

#pragma once // Ensures the header file is compiled only once to prevent multiple definition errors

#include <string> // Include for std::string class to handle string operations

using namespace std; // Use the standard namespace, avoids typing std:: before functions and objects

class Encoding 
{
    public:
        /*
            [ Function: encodeMssg ]
             
            This function encodes a message using a custom ciphering technique involving shifting ASCII character values.
            It takes a string as input and a key for the encoding process.
            The function returns the encoded message as a string.
        */
        static string encodeMssg(const string& message, int key)
        {
            string encodedMessage = message; // Create a copy of the original message to hold the encoded message

            // Iterate through each character in the message and shift its ASCII value by the specified key
            // Since some ASCII characters are non-printable, we will only shift printable characters (ASCII 32 to 126)
            // That way, encoded messages aren't filled with non-printable characters that may cause issues during transmission or display
            for (char& ch : encodedMessage)
            {
                // Check if the character is printable (ASCII 32 to 126)
                // If it is, shift the ASCII value by the key and wrap around if it goes beyond the printable range
                if (ch >= 32 && ch <= 126)
                    ch = static_cast<char>(32 + (ch - 32 + key) % 95);  // Static cast to char to ensure the result is a character after shifting and wrapping around

            }

            return encodedMessage;
        }

        /*
            [ Function: decodeMssg ]
             
            This function decodes a message that was encoded using the custom ciphering technique.
            It takes a string as input and a key for the decoding process.
            The function returns the decoded message as a string.
        */
        static string decodeMssg(const string& message, int key)
        {
            string originalMessage = message; // Create a copy of the encoded message to hold the decoded message

            // Since some values may be negative after shifting back, we will add 95 to ensure the result is positive before applying the modulo operation
            int shift = key % 95;
            if (shift < 0) shift += 95;

            // Iterate through each character in the encoded message and shift its ASCII value back by the specified key
            // Same process as encoding, now in reverse order
            for (char& ch : originalMessage)
            {
                const auto value = static_cast<unsigned char>(ch); // Cast to unsigned char to ensure the value is treated as a positive integer for the calculations
                if (ch >= 32 && ch <= 126)
                    ch = static_cast<char>(32 + (value - 32 - shift + 95) % 95); // Static cast to char to ensure the result is a character after shifting back and wrapping around
            }

            return originalMessage;
        }

};