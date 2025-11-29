#include "common.hpp"
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 6) {
        std::cerr << "Usage: " << argv[0] << " <m> <n> <k> <q> <output_dir>" << std::endl;
        return 1;
    }

    uint32_t m = std::stoull(argv[1]); // Users
    uint32_t n = std::stoull(argv[2]); // Items
    uint32_t k = std::stoull(argv[3]); // Features (unused here, but good for consistency)
    uint32_t q = std::stoull(argv[4]); // Queries
    std::string output_dir = argv[5];

    std::ofstream q0_file(output_dir + "/queries_p0.bin", std::ios::binary);
    std::ofstream q1_file(output_dir + "/queries_p1.bin", std::ios::binary);

    if (!q0_file || !q1_file) {
        std::cerr << "Error opening output files in " << output_dir << std::endl;
        return 1;
    }

    std::mt19937& gen = get_prg_engine();
    std::uniform_int_distribution<uint32_t> user_dist(0, m - 1);
    std::uniform_int_distribution<uint32_t> item_dist(0, n - 1);
    std::uniform_int_distribution<int32_t> share_dist;

    std::cout << "Generating " << q << " queries for m=" << m << ", n=" << n << ", k=" << k << "..." << std::endl;

    for (uint32_t i = 0; i < q; ++i) {
        uint32_t user_idx = user_dist(gen);
        uint32_t item_idx = item_dist(gen);

        int64_t j0 = share_dist(gen);
        int64_t j1 = (int64_t)item_idx - j0;

        auto keys = generateDPF(item_idx, 0, n);
        DPFKey k0 = keys.first;
        DPFKey k1 = keys.second;
        
        q0_file.write(reinterpret_cast<const char*>(&user_idx), sizeof(user_idx));
        q0_file.write(reinterpret_cast<const char*>(&j0), sizeof(j0));
        write_key(q0_file, k0);

        q1_file.write(reinterpret_cast<const char*>(&user_idx), sizeof(user_idx));
        q1_file.write(reinterpret_cast<const char*>(&j1), sizeof(j1));
        write_key(q1_file, k1);

        if (i % (q/10 + 1) == 0) {
             std::cout << "  Generated query " << i << " (User: " << user_idx << ", Item: " << item_idx << ")" << std::endl;
        }
    }

    std::cout << "Successfully generated query files in " << output_dir << std::endl;
    q0_file.close();
    q1_file.close();
    return 0;
}