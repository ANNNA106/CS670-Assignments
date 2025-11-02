#pragma once
#include <utility>
#include <boost/asio.hpp>
#include <boost/asio/awaitable.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <iostream>
#include <random>
#include <fstream>
#include <vector>
#include <string>
#include <sstream>

using boost::asio::awaitable;
using boost::asio::co_spawn;
using boost::asio::detached;
using boost::asio::use_awaitable;
using boost::asio::ip::tcp;
namespace this_coro = boost::asio::this_coro;

// Program arguments structure
struct Args {
    uint32_t numUsers;
    uint32_t numItems;
    uint32_t numFeatures;
    uint32_t numQueries;
};

// Query entry structure
struct QueryEntry {
    uint32_t i;  // user index
    uint32_t j0; // first share of item index
    uint32_t j1; // second share of item index
};

inline Args parseArgs(int argc, char* argv[]) {
    Args args = {0, 0, 0, 0};

    for (int i = 1; i < argc; i += 2) {
        if (i + 1 >= argc) {
            throw std::runtime_error("Missing argument value");
        }
        
        std::string flag = argv[i];
        int value = std::stoi(argv[i + 1]);
        
        if (flag == "-users" || flag == "-m") {
            args.numUsers = static_cast<uint32_t>(value);
        } else if (flag == "-items" || flag == "-n") {
            args.numItems = static_cast<uint32_t>(value);
        } else if (flag == "-features" || flag == "-k") {
            args.numFeatures = static_cast<uint32_t>(value);
        } else if (flag == "-queries" || flag == "-q") {
            args.numQueries = static_cast<uint32_t>(value);
        } else {
            throw std::runtime_error("Unknown flag: " + flag);
        }
    }
    
    if (args.numUsers == 0 || args.numItems == 0 || args.numFeatures == 0 || args.numQueries == 0) {
        throw std::runtime_error("All parameters must be positive");
    }
    
    return args;
}

// Read a single query from the input stream
inline bool read_query(std::ifstream& in, QueryEntry& qe) {
    std::string line;
    if (!std::getline(in, line) || line.empty()) {
        return false;
    }
    
    std::stringstream ss(line);
    if (!(ss >> qe.i >> qe.j0 >> qe.j1)) {
        return false;
    }
    
    return true;
}

// Read a specific row from a matrix file by index
inline bool read_row_by_index(const std::string& filePath, uint32_t rowIndex, uint32_t numCols, std::vector<uint32_t>& row) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        return false;
    }
    
    std::string line;
    uint32_t currentRow = 0;
    
    // Skip to the desired row
    while (currentRow < rowIndex && std::getline(file, line)) {
        currentRow++;
    }
    
    // Read the target row
    if (currentRow == rowIndex && std::getline(file, line)) {
        row.clear();
        row.reserve(numCols);
        
        std::stringstream ss(line);
        std::string token;
        
        while (std::getline(ss, token, ' ') && row.size() < numCols) {
            row.push_back(static_cast<uint32_t>(std::stoul(token)));
        }
        
        return row.size() == numCols;
    }
    
    return false;
}


inline uint32_t random_uint32() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<uint32_t> dis;
    return dis(gen);
}

// Blind by XOR mask
inline uint32_t blind_value(uint32_t v) {
    return v ^ 0xDEADBEEF;
}
