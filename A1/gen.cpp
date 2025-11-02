#include "common.hpp"
#include <iostream>
#include <vector>
#include <fstream>
#include <string>

using namespace std;

// gnerating data
static void write_matrix(const string& path, uint32_t rows, uint32_t cols, const vector<uint32_t>& data) {
    ofstream write(path);
    for (uint32_t i = 0; i < rows; ++i) {
        for (uint32_t j = 0; j < cols; ++j) {
            write << data[i * cols + j];
            if (j + 1 < cols) write << ' ';
        }
        write << '\n';
    }
}

static void gen(const Args& args) {
    const uint32_t users = args.numUsers;
    const uint32_t items = args.numItems;
    const uint32_t features = args.numFeatures;
    const uint32_t queries = args.numQueries;

    cout << "Generating data with users=" << users << " items=" << items << " features=" << features << " queries=" << queries << std::endl;

    vector<uint32_t> U(users * features);
    vector<uint32_t> V(items * features);
    for (auto& x : U) x = random_uint32() % 64; // to keep them small for testing
    for (auto& x : V) x = random_uint32() % 64;

    // Additive shares (mod 2^32)
    vector<uint32_t> V0(items * features), V1(items * features), U0(users * features), U1(users * features);
    for (uint32_t idx = 0; idx < items * features; ++idx) {
        const uint32_t x = V[idx];
        const uint32_t rnd = random_uint32(); 
        V0[idx] = rnd;
        V1[idx] = x - rnd;
    }
    for (uint32_t idx = 0; idx < users * features; ++idx) {
        const uint32_t rnd = random_uint32(); 
        const uint32_t x = U[idx];
        U0[idx] = rnd;
        U1[idx] = x - rnd;
    }

    // Generate queries: i is user number, j is item number, split j = j0 + j1 (mod n)
    ofstream qout("queries.txt");
    for (uint32_t qi = 0; qi < queries; ++qi) {
        uint32_t i = (users == 0 ? 0u : (random_uint32() % users));
        uint32_t j = (items == 0 ? 0u : (random_uint32() % items));
        uint32_t j0 = (items == 0 ? 0u : (random_uint32() % items));
        uint32_t j1 = (items == 0 ? 0u : ((j + items - (j0 % items)) % items));
        qout << i << ' ' << j0 << ' ' << j1 << '\n';
    }

    // Write originals (for debugging) and shares
    write_matrix("U.txt", users, features, U);
    write_matrix("V.txt", items, features, V);
    write_matrix("U0.txt", users, features, U0);
    write_matrix("U1.txt", users, features, U1);
    write_matrix("V0.txt", items, features, V0);
    write_matrix("V1.txt", items, features, V1);

    cout << "Generated " << queries << " queries" << endl;
    cout << "Generated files: U.txt, V.txt, U0.txt, U1.txt, V0.txt, V1.txt, queries.txt" << endl;
}

int main(int argc, char* argv[]) {
    try {
        Args args = parseArgs(argc, argv);
        gen(args);
        return 0;
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
        return 1;
    }
}
