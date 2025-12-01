#ifndef SKEY_UTILS_H
#define SKEY_UTILS_H

#include <string>
#include <vector>
#include <iomanip>
#include <stdexcept>
#include <openssl/md5.h>

#include <iostream>

using namespace std;

class SKeyUtils {
public:
    static string generateHash(const string& seed, const string& password, int& seq);
    static string hexToWords(const string& hex);
    static string wordsToHex(const string& words);
    static vector<unsigned char> hexToBytes(const string& hex);
    static string bytesToHex(const vector<unsigned char>& bytes);
    static string computeMD5(const string& data);
    static string md5To64Bit(const string& md5Hash);
    
private:
    static const char* dictionary[2048];
};

#endif