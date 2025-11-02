#include "common.hpp"
#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <iomanip>
#include <tuple>

// Reconstruct matrix from shares
std::vector<std::vector<uint32_t>> reconstruct_matrix(const std::string& share0_path, const std::string& share1_path, uint32_t rows, uint32_t cols) {
    std::vector<std::vector<uint32_t>> reconstructed(rows, std::vector<uint32_t>(cols));
    
    for (uint32_t r = 0; r < rows; ++r) {
        std::vector<uint32_t> share0, share1;
        if (read_row_by_index(share0_path, r, cols, share0) && read_row_by_index(share1_path, r, cols, share1)) {
            for (uint32_t c = 0; c < cols; ++c) {
                reconstructed[r][c] = share0[c] + share1[c];
            }
        } else {
            std::cerr << "Failed to read row " << r << " from shares" << std::endl;
            std::fill(reconstructed[r].begin(), reconstructed[r].end(), 0);
        }
    }
    return reconstructed;
}

// Read original matrix from file
std::vector<std::vector<uint32_t>> read_original_matrix(const std::string& path, uint32_t rows, uint32_t cols) {
    std::vector<std::vector<uint32_t>> matrix(rows, std::vector<uint32_t>(cols));
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Failed to open " << path << std::endl;
        return matrix;
    }
    
    for (uint32_t r = 0; r < rows; ++r) {
        for (uint32_t c = 0; c < cols; ++c) {
            file >> matrix[r][c];
        }
    }
    return matrix;
}

// Read queries from TXT
std::vector<std::tuple<uint32_t, uint32_t, uint32_t>> read_queries(const std::string& path) {
    std::vector<std::tuple<uint32_t, uint32_t, uint32_t>> queries;
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Failed to open " << path << std::endl;
        return queries;
    }
    
    std::string line;
    while (std::getline(file, line) && !line.empty()) {
        std::stringstream ss(line);
        uint32_t i, j0, j1;
        if (ss >> i >> j0 >> j1) {
            queries.emplace_back(i, j0, j1);
        }
    }
    return queries;
}

// Compute dot product
uint32_t dot_product(const std::vector<uint32_t>& u, const std::vector<uint32_t>& v) {
    uint32_t result = 0;
    for (size_t i = 0; i < u.size() && i < v.size(); ++i) {
        result += u[i] * v[i];
    }
    return result;
}

void verify_updates(const Args& args) {
    std::cout << "=== VERIFICATION STARTING ===" << std::endl;
    std::cout << "Parameters: m=" << args.numUsers << " n=" << args.numItems 
              << " k=" << args.numFeatures << " q=" << args.numQueries << std::endl;
    
    // Read original matrices
    std::cout << "Reading original matrices..." << std::endl;
    auto U_original = read_original_matrix("U.txt", args.numUsers, args.numFeatures);
    auto V_original = read_original_matrix("V.txt", args.numItems, args.numFeatures);
    
    // Read queries
    std::cout << "Reading queries..." << std::endl;
    auto queries = read_queries("queries.txt");
    
    // Reconstruct FINAL user matrices from shares
    std::cout << "Reconstructing user matrices from shares..." << std::endl;
    auto U_final = reconstruct_matrix("U0.txt", "u1.txt", args.numUsers, args.numFeatures);
    
    std::cout << "\n=== VERIFICATION RESULTS ===" << std::endl;
    
    // Simulate the sequential updates and compare with final state
    std::vector<std::vector<uint32_t>> U_expected = U_original;
    bool all_correct = true;
    
    // Process all queries to get expected final state
    for (size_t q = 0; q < queries.size() && q < args.numQueries; ++q) {
        auto [user_i, j0, j1] = queries[q];
        uint32_t item_j = (j0 + j1) % args.numItems;
        
        // Compute expected dot product and delta
        uint32_t dot_prod = dot_product(U_expected[user_i], V_original[item_j]);
        uint32_t delta = 1 - dot_prod;  // This will handle modular arithmetic automatically
        
        std::cout << "\n--- Query " << q << ": User " << user_i << ", Item " << item_j 
                  << " (j0=" << j0 << ", j1=" << j1 << ") ---" << std::endl;
        std::cout << "Expected dot product: " << dot_prod << std::endl;
        std::cout << "Expected delta: " << delta << std::endl;
        
        // Apply the update to get next expected state
        for (uint32_t f = 0; f < args.numFeatures; ++f) {
            U_expected[user_i][f] = U_expected[user_i][f] + V_original[item_j][f] * delta;
        }
        
        std::cout << "Updated user " << user_i << " profile in simulation" << std::endl;
    }
    
    // Now compare final expected state with final actual state
    std::cout << "\n=== FINAL STATE COMPARISON ===" << std::endl;
    for (uint32_t user_i = 0; user_i < args.numUsers; ++user_i) {
        bool user_correct = true;
        for (uint32_t f = 0; f < args.numFeatures; ++f) {
            if (U_expected[user_i][f] != U_final[user_i][f]) {
                user_correct = false;
                if (user_correct) { // Print header only once per user
                    std::cout << "User " << user_i << " MISMATCH:" << std::endl;
                }
                std::cout << "  Feature " << f << ": expected " 
                         << U_expected[user_i][f] << ", got " << U_final[user_i][f] << std::endl;
            }
        }
        
        if (user_correct) {
            // Check if this user was updated (appears in any query)
            bool user_was_updated = false;
            for (const auto& [query_user, j0, j1] : queries) {
                if (query_user == user_i) {
                    user_was_updated = true;
                    break;
                }
            }
            
            if (user_was_updated) {
                std::cout << "User " << user_i << " CORRECT" << std::endl;
            }
        } else {
            all_correct = false;
        }
    }
    
    std::cout << "\n=== FINAL VERIFICATION RESULT ===" << std::endl;
    if (all_correct) {
        std::cout << "ALL UPDATES VERIFIED CORRECTLY!" << std::endl;
    } else {
        std::cout << "SOME UPDATES ARE INCORRECT!" << std::endl;
    }
    std::cout << "===============================" << std::endl;
}

int main(int argc, char* argv[]) {
    try {
        Args args = parseArgs(argc, argv);
        verify_updates(args);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
}