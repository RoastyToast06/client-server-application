/*
    [ COIS-4310H Assignment 2: TCP Client-Server Application Checksum ]
    [ Aiden Gomes - 0801606 ] - Nov 2026

    This header file defines the Checksum class, which is used to calculate and verify checksums for data integrity in the application.
    For the purposes of this assignment, the Checksum class is designed to:
        - Creating a checksum for packets sent between the client and the server
        - Verify the checksum on the server side by recalculating the checksum and comparing it to the received checksum
    The Checksum class is used to ensure that data sent between a client & the server are uncorrupted and maintain data integrity during transmission.
    For this assignment, packets will be randomly corrupted for testing purposes, and the checksum will be used to detect these corruptions.
*/

#pragma once // Ensures the header file is compiled only once to prevent multiple definition errors

class Checksum
{
    public:
        /*
            [ Function: calculateChecksum ]
            
            This function calculates the checksum for the given data.
            For simplicity, checksum is the sum of the ASCII values of the data characters.
            It takes a string as input and returns the calculated checksum as an integer.
        */
        static int calculateChecksum(const string& data)
        {
            // Initialize checksum to 0
            int checksum = 0;

            // Iterate through each character in the data and add its ASCII value to the checksum
            // The static_cast<int> is used to convert the character to its corresponding ASCII integer value
            for (char c : data)
                checksum += static_cast<int>(c);

            return checksum;
        }

        /*
            [ Function: verifyChecksum ]
             
            This function verifies the checksum for the given data.
            It takes a string & int checksum as input and returns true if the calculated checksum matches the provided checksum; false otherwise.
            This way, the server can verify through a boolean return value rather than having to compare the calculated checksum to the provided checksum manually.
        */
        static bool verifyChecksum(const string& data, int expectedChecksum)
        {
            return calculateChecksum(data) == expectedChecksum;
        }        
};