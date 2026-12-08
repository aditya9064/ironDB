/** Course: CSC2210
Instructor: Dr. Ukegbu
Last Modifier: Khushal Lingamaneni
Last Modified: 2026-12-07
**/

#include "Checksum.h"
#include <fstream>
#include <sstream>
using namespace std;

// Keeps the checksum from getting too big for a long long.
const long long CHECKSUM_MOD{1000000007};

// Adds up the code of every character. Each code is multiplied by its
// position (1, 2, 3, ...), so swapping two characters also changes the sum,
// not just changing one.
long long checksumOf(const string& text) {
    long long sum{0};
    for (int i = 0; i < static_cast<int>(text.length()); i++) {
        long long code{static_cast<unsigned char>(text[i])};
        sum = (sum + code * (i + 1)) % CHECKSUM_MOD;
    }
    return sum;
}

bool addChecksum(const string& fileName) {
    ifstream in(fileName);
    if (!in) {
        return false;
    }
    // Read the file back line by line into one string.
    string text;
    string line;
    while (getline(in, line)) {
        text += line + "\n";
    }
    in.close();

    // ios::app adds the line at the end instead of erasing the file.
    ofstream out(fileName, ios::app);
    if (!out) {
        return false;
    }
    out << "CHECKSUM " << checksumOf(text) << endl;
    out.close();
    return !out.fail();
}

ChecksumResult checkFile(const string& fileName) {
    ifstream in(fileName);
    if (!in) {
        return CHECKSUM_MISSING;
    }
    // The checksum is on the last line, so every line except the last one is
    // part of the text. We only know a line was not the last one once the
    // next line has been read, so the text always stays one line behind.
    string text;
    string line;
    string lastLine;
    bool haveLine{false};
    while (getline(in, line)) {
        if (haveLine) {
            text += lastLine + "\n";
        }
        lastLine = line;
        haveLine = true;
    }
    in.close();

    // Split the last line into the word and the number.
    stringstream words(lastLine);
    string word;
    long long savedChecksum{0};
    if (!(words >> word >> savedChecksum) || word != "CHECKSUM") {
        return CHECKSUM_MISSING;
    }
    if (savedChecksum != checksumOf(text)) {
        return CHECKSUM_WRONG;
    }
    return CHECKSUM_OK;
}
