// #6
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

struct InputClosed {};

std::string trim(const std::string& text) {
    std::size_t first = 0;
    while (first < text.size() && std::isspace(static_cast<unsigned char>(text[first]))) first++;
    std::size_t last = text.size();
    while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1]))) last--;
    return text.substr(first, last - first);
}

std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line)) throw InputClosed{};
    return trim(line);
}

long long readInteger(const std::string& prompt, long long low, long long high) {
    while (true) {
        std::string value = readLine(prompt);
        try {
            std::size_t used = 0;
            long long number = std::stoll(value, &used);
            if (used == value.size() && number >= low && number <= high) return number;
        } catch (...) {
        }
        std::cout << "Please enter a whole number from " << low << " to " << high << ".\n";
    }
}

const std::string magic = "CPPENC1";

std::uint64_t checksum(const std::vector<unsigned char>& data) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (unsigned char byte : data) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::string toHex(std::uint64_t value) {
    std::ostringstream out;
    out << std::hex << std::setw(16) << std::setfill('0') << value;
    return out.str();
}

bool fromHex(const std::string& text, std::uint64_t& value) {
    if (text.size() != 16) return false;
    try {
        std::size_t used = 0;
        value = std::stoull(text, &used, 16);
        return used == text.size();
    } catch (...) {
        return false;
    }
}

void applyKeyStream(std::vector<unsigned char>& data, const std::string& key) {
    std::uint64_t state = checksum(std::vector<unsigned char>(key.begin(), key.end()));
    for (std::size_t i = 0; i < data.size(); i++) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        unsigned char keyByte = static_cast<unsigned char>(key[i % key.size()]);
        unsigned char streamByte = static_cast<unsigned char>((state >> 32) & 0xFF);
        data[i] = static_cast<unsigned char>(data[i] ^ keyByte ^ streamByte);
    }
}

bool readAll(const std::string& name, std::vector<unsigned char>& data) {
    std::ifstream file(name, std::ios::binary);
    if (!file) return false;
    data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return true;
}

bool writeAll(const std::string& name, const std::vector<unsigned char>& data) {
    std::ofstream file(name, std::ios::binary);
    if (!file) return false;
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(file);
}

std::string encryptedName(const std::string& name) {
    return name + ".enc";
}

std::string decryptedName(const std::string& name) {
    if (name.size() > 4 && name.substr(name.size() - 4) == ".enc") {
        return name.substr(0, name.size() - 4) + ".dec";
    }
    return "decrypted_" + name;
}

void encryptFile(const std::string& inputName, const std::string& key) {
    std::vector<unsigned char> plain;
    if (!readAll(inputName, plain)) {
        std::cout << "Error: could not open input file " << inputName << ".\n";
        return;
    }
    std::string outputName = encryptedName(inputName);
    if (outputName == inputName) {
        std::cout << "Error: output file would overwrite the input file.\n";
        return;
    }
    std::string header = magic + "\n" + toHex(checksum(plain)) + "\n";
    std::vector<unsigned char> cipher = plain;
    applyKeyStream(cipher, key);
    std::vector<unsigned char> output(header.begin(), header.end());
    output.insert(output.end(), cipher.begin(), cipher.end());
    if (!writeAll(outputName, output)) {
        std::cout << "Error: could not write output file " << outputName << ".\n";
        return;
    }
    std::cout << "Encrypted " << plain.size() << " bytes to " << outputName << ".\n";
}

void decryptFile(const std::string& inputName, const std::string& key) {
    std::vector<unsigned char> raw;
    if (!readAll(inputName, raw)) {
        std::cout << "Error: could not open input file " << inputName << ".\n";
        return;
    }
    std::string content(raw.begin(), raw.end());
    std::size_t firstNewline = content.find('\n');
    std::size_t secondNewline = firstNewline == std::string::npos ? std::string::npos : content.find('\n', firstNewline + 1);
    if (firstNewline == std::string::npos || secondNewline == std::string::npos ||
        content.substr(0, firstNewline) != magic) {
        std::cout << "Error: file was not produced by this program (missing header).\n";
        return;
    }
    std::uint64_t expected = 0;
    if (!fromHex(content.substr(firstNewline + 1, secondNewline - firstNewline - 1), expected)) {
        std::cout << "Error: corrupted header checksum.\n";
        return;
    }
    std::vector<unsigned char> plain(raw.begin() + static_cast<std::ptrdiff_t>(secondNewline + 1), raw.end());
    applyKeyStream(plain, key);
    if (checksum(plain) != expected) {
        std::cout << "Error: integrity check failed. Wrong key or file was modified. Nothing written.\n";
        return;
    }
    std::string outputName = decryptedName(inputName);
    if (outputName == inputName) {
        std::cout << "Error: output file would overwrite the input file.\n";
        return;
    }
    if (!writeAll(outputName, plain)) {
        std::cout << "Error: could not write output file " << outputName << ".\n";
        return;
    }
    std::cout << "Decrypted " << plain.size() << " bytes to " << outputName << ". Integrity check passed.\n";
}

int main() {
    std::cout << "File Encryption Tool\nNote: XOR keystream with integrity checksum for learning purposes, not secure encryption.\n";
    try {
        while (true) {
            std::cout << "\n1. Encrypt File\n2. Decrypt File\n3. Exit\n";
            long long choice = readInteger("Enter choice: ", 1, 3);
            if (choice == 3) return 0;
            std::string filename;
            while (filename.empty()) filename = readLine("Enter file name: ");
            std::string key;
            while (key.empty()) key = readLine("Enter key (any text): ");
            if (choice == 1) encryptFile(filename, key);
            else decryptFile(filename, key);
        }
    } catch (const InputClosed&) {
        std::cout << "\nInput closed. Exiting.\n";
        return 0;
    }
}
