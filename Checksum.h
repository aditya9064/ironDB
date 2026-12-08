/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Khushal Lingamaneni
Last Modified: 2026-12-07
**/

#ifndef CHECKSUM_H
#define CHECKSUM_H

#include <string>

// A checksum is a number worked out from every character in a file. It is
// written as the last line of the save file:
//   CHECKSUM 123456
// When the file is loaded, the number is worked out again. If one character
// was changed (by damage or by editing the file by hand), the numbers will
// not match.

enum ChecksumResult {
    CHECKSUM_OK,      // The checksum line is there and matches.
    CHECKSUM_MISSING, // There is no checksum line (or no file).
    CHECKSUM_WRONG    // The checksum line is there but does not match.
};

// Works out the checksum of some text.
long long checksumOf(const std::string& text);

// Reads the whole file, works out its checksum, and adds the CHECKSUM line
// at the end. Returns false if something went wrong.
bool addChecksum(const std::string& fileName);

// Checks the CHECKSUM line at the end of a file against the rest of the file.
ChecksumResult checkFile(const std::string& fileName);

#endif
