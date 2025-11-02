#include "common.hpp"
#include <fstream>
#include <vector>
#include <sstream>

using namespace std;

#if !defined(ROLE_p0) && !defined(ROLE_p1)
#error "ROLE must be defined as ROLE_p0 or ROLE_p1"
#endif

// ----------------------- Setup connections -----------------------

// Setup connection to P2 (P0/P1 act as clients, P2 acts as server)
awaitable<tcp::socket> setup_server_connection(boost::asio::io_context& io_context, tcp::resolver& resolver) {
    tcp::socket sock(io_context);
    auto endpoints_p2 = resolver.resolve("p2", "9002");
    co_await boost::asio::async_connect(sock, endpoints_p2, use_awaitable);
    co_return sock;
}

// Setup peer connection between P0 and P1
awaitable<tcp::socket> setup_peer_connection(boost::asio::io_context& io_context, tcp::resolver& resolver) {
    tcp::socket sock(io_context);
#ifdef ROLE_p0
    auto endpoints_p1 = resolver.resolve("p1", "9001");
    co_await boost::asio::async_connect(sock, endpoints_p1, use_awaitable);
#else
    tcp::acceptor acceptor(io_context, tcp::endpoint(tcp::v4(), 9001));
    sock = co_await acceptor.async_accept(use_awaitable);
#endif
    co_return sock;
}

// Receive one-hot vector shares from P2
awaitable<void> recv_onehot_shares_from_P2(tcp::socket& sock, std::vector<uint32_t>& e_j_share, uint32_t num_items) {
    // Receive e_j shares
    e_j_share.resize(num_items);
    co_await boost::asio::async_read(sock, boost::asio::buffer(e_j_share), use_awaitable);
}

// Receive Beaver triples from P2
awaitable<void> recv_beaver_triples_from_P2(tcp::socket& sock, std::vector<uint32_t>& a_share, 
                                           std::vector<uint32_t>& b_share, std::vector<uint32_t>& c_share, uint32_t k) {
    a_share.resize(k);
    b_share.resize(k);
    c_share.resize(k);
    co_await boost::asio::async_read(sock, boost::asio::buffer(a_share), use_awaitable);
    co_await boost::asio::async_read(sock, boost::asio::buffer(b_share), use_awaitable);
    co_await boost::asio::async_read(sock, boost::asio::buffer(c_share), use_awaitable);
}

// SIMPLE: Direct item vector lookup using one-hot vector shares
awaitable<std::vector<uint32_t>> item_lookup(
    tcp::socket& otherPartySocket,
    const std::string& vbPath,
    std::vector<uint32_t>& e_j_share,  // shares of one-hot vector for item j
    uint32_t num_items,
    uint32_t k) {
    
    std::cout << "Starting simple one-hot vector lookup..." << std::endl;
    
    // Exchange one-hot vector shares to reconstruct the target item index
    std::vector<uint32_t> e_j_other(num_items);
    co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(e_j_share), use_awaitable);
    co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(e_j_other), use_awaitable);
    
    // Reconstruct one-hot vector: e_j = e_j_share0 + e_j_share1
    std::vector<uint32_t> e_j_reconstructed(num_items);
    for (uint32_t i = 0; i < num_items; ++i) {
        e_j_reconstructed[i] = e_j_share[i] + e_j_other[i];
    }
    
    uint32_t target_item = 0;
    for (uint32_t i = 0; i < num_items; ++i) {
        if (e_j_reconstructed[i] == 1) {
            target_item = i;
            break;
        }
    }
    
    std::cout << "Target item: " << target_item << std::endl;
    
    // Load the target item's feature vector shares
    std::vector<uint32_t> result_share(k);
    if (!read_row_by_index(vbPath, target_item, k, result_share)) {
        std::cerr << "Failed to read V share row " << target_item << std::endl;
        std::fill(result_share.begin(), result_share.end(), 0);
    }
    
    co_return result_share;
}

// CORRECTED: MPC Dot Product using Beaver triples
awaitable<uint32_t> mpc_dot_product(tcp::socket& otherPartySocket, const std::vector<uint32_t>& Ub, 
                                  const std::vector<uint32_t>& v_share, const std::vector<uint32_t>& a_share,
                                  const std::vector<uint32_t>& b_share, const std::vector<uint32_t>& c_share, uint32_t k) {
    
    // Step 1: Compute masked values e = u - a, f = v - b
    std::vector<uint32_t> e(k), f(k);
    for (uint32_t i = 0; i < k; ++i) {
        e[i] = Ub[i] - a_share[i];
        f[i] = v_share[i] - b_share[i];
    }
    
    // Step 2: Exchange masked values to open them
    std::vector<uint32_t> e_other(k), f_other(k);
    co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(e), use_awaitable);
    co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(f), use_awaitable);
    co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(e_other), use_awaitable);
    co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(f_other), use_awaitable);
    
    // Step 3: Reconstruct e and f
    std::vector<uint32_t> e_open(k), f_open(k);
    for (uint32_t i = 0; i < k; ++i) {
        e_open[i] = e[i] + e_other[i];
        f_open[i] = f[i] + f_other[i];
    }
    
    // Step 4: Compute dot product share using Beaver's formula
    uint32_t dot_product_share = 0;
    for (uint32_t i = 0; i < k; ++i) {
        uint32_t term = c_share[i] + f_open[i] * a_share[i] + e_open[i] * b_share[i];
#ifdef ROLE_p0
        // Only P0 adds the e*f term
        term += e_open[i] * f_open[i];
#endif
        dot_product_share += term;
    }
    
    co_return dot_product_share;
}

// 1 - u[i]·v[j]
uint32_t compute_delta_share(uint32_t dot_product_share) {
#ifdef ROLE_p0
    return 0 - dot_product_share;
#else
    return 1 - dot_product_share; 
#endif
}

// Receive vector-scalar triples from P2
awaitable<void> recv_vector_scalar_triples_from_P2(tcp::socket& sock, std::vector<uint32_t>& A_share, 
                                                   std::vector<uint32_t>& B_share, std::vector<uint32_t>& C_share, uint32_t k) {
    A_share.resize(k);
    B_share.resize(1);  // B is a scalar
    C_share.resize(k);
    co_await boost::asio::async_read(sock, boost::asio::buffer(A_share), use_awaitable);
    co_await boost::asio::async_read(sock, boost::asio::buffer(B_share), use_awaitable);
    co_await boost::asio::async_read(sock, boost::asio::buffer(C_share), use_awaitable);
}

// CORRECTED: MPC Vector-Scalar Multiplication
awaitable<std::vector<uint32_t>> mpc_vector_scalar_multiply(tcp::socket& otherPartySocket, 
                                                             const std::vector<uint32_t>& vb, 
                                                             uint32_t deltab,
                                                             const std::vector<uint32_t>& Ab,
                                                             const std::vector<uint32_t>& Bb,
                                                             const std::vector<uint32_t>& Cb, 
                                                             uint32_t k) {
    
    // masked values Db = v - A, Eb = δ - B
    std::vector<uint32_t> Db(k);
    uint32_t Eb = deltab - Bb[0];
    
    for (uint32_t i = 0; i < k; ++i) {
        Db[i] = vb[i] - Ab[i];
    }
    
    // Exchange masked values
    std::vector<uint32_t> Db_other(k);
    uint32_t Eb_other;
    co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(Db), use_awaitable);
    co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(&Eb, sizeof(Eb)), use_awaitable);
    co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(Db_other), use_awaitable);
    co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(&Eb_other, sizeof(Eb_other)), use_awaitable);
    
    // Reconstruct D and E
    std::vector<uint32_t> Db_open(k);
    uint32_t Eb_open = Eb + Eb_other;
    for (uint32_t i = 0; i < k; ++i) {
        Db_open[i] = Db[i] + Db_other[i];
    }
    
    // Compute vector-scalar multiplication shares
    std::vector<uint32_t> result_share(k);
    for (uint32_t i = 0; i < k; ++i) {
        uint32_t term = Cb[i] + Eb_open * Ab[i] + Db_open[i] * Bb[0];
#ifdef ROLE_p0
        term += Db_open[i] * Eb_open;
#endif
        result_share[i] = term;
    }
    
    co_return result_share;
}

// Update user profile in file with proper synchronization
awaitable<void> update_user_profile_in_file_sync(tcp::socket& otherPartySocket, const std::string& ubPath, uint32_t user_index, 
                                const std::vector<uint32_t>& Ub, 
                                const std::vector<uint32_t>& vj_delta_share, 
                                uint32_t k) {
    
    // Synchronization: ensure both parties read current state together
    std::vector<uint32_t> sync_signal(1, 0);
    co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(sync_signal), use_awaitable);
    co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(sync_signal), use_awaitable);
    
    // Read current user profile
    std::vector<uint32_t> current_u;
    if (!read_row_by_index(ubPath, user_index, k, current_u)) {
        std::cerr << "Failed to read current user " << user_index << std::endl;
        co_return;
    }
    
    // u[i] = u[i] + v[j]·δ
    std::vector<uint32_t> updated_u(k);
    for (uint32_t i = 0; i < k; ++i) {
        updated_u[i] = current_u[i] + vj_delta_share[i];
    }
    
    // DEBUG: Print profile update information
#ifdef ROLE_p0
    std::cout << "[DEBUG] P0 User " << user_index << " profile update (first 3 features):" << std::endl;
    std::cout << "[DEBUG] P0 Before: ";
#else
    std::cout << "[DEBUG] P1 User " << user_index << " profile update (first 3 features):" << std::endl;
    std::cout << "[DEBUG] P1 Before: ";
#endif
    for (uint32_t i = 0; i < std::min<uint32_t>(3, k); ++i) {
        std::cout << current_u[i] << " ";
    }
    std::cout << std::endl;
    
#ifdef ROLE_p0
    std::cout << "[DEBUG] P0 After:  ";
#else
    std::cout << "[DEBUG] P1 After:  ";
#endif
    for (uint32_t i = 0; i < std::min<uint32_t>(3, k); ++i) {
        std::cout << updated_u[i] << " ";
    }
    std::cout << std::endl;
    
    // Another synchronization before writing
    co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(sync_signal), use_awaitable);
    co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(sync_signal), use_awaitable);
    
    // Write updated profile back to file
    std::ifstream in(ubPath);
    if (!in.is_open()) {
        std::cerr << "Failed to open file for reading: " << ubPath << std::endl;
        co_return;
    }
    
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) {
        lines.push_back(line);
    }
    in.close();
    
    // Update the specific line
    if (user_index < lines.size()) {
        std::stringstream ss;
        for (uint32_t i = 0; i < k; ++i) {
            ss << updated_u[i];
            if (i + 1 < k) ss << ' ';
        }
        lines[user_index] = ss.str();
    } else {
        std::cerr << "User index " << user_index << " out of range (file has " << lines.size() << " lines)" << std::endl;
        co_return;
    }
    
    // Write back to file
    std::ofstream out(ubPath);
    if (!out.is_open()) {
        std::cerr << "Failed to open file for writing: " << ubPath << std::endl;
        co_return;
    }
    
    for (const auto& l : lines) {
        out << l << '\n';
    }
    
    if (!out.good()) {
        cerr << "Error occurred while writing to file: " << ubPath << endl;
    }
    
    // Final synchronization after writing
    co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(sync_signal), use_awaitable);
    co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(sync_signal), use_awaitable);
}

// Main protocol
awaitable<void> run(boost::asio::io_context& io_context, const Args& args, const std::string& ubPath, const std::string& vbPath) {
    tcp::resolver resolver(io_context);


    tcp::socket serverSocket = co_await setup_server_connection(io_context, resolver);
    tcp::socket otherPartySocket = co_await setup_peer_connection(io_context, resolver);

    // Process queries
    std::ifstream qin("queries.txt");
    QueryEntry qe{};
    
    uint32_t query_count = 0;
    while (read_query(qin, qe) && query_count < args.numQueries) {
        std::cout << "Queries " << query_count << ": i=" << qe.i << " j0=" << qe.j0 << " j1=" << qe.j1 << std::endl;

        // Receive one-hot vector shares from P2
        std::vector<uint32_t> e_j_share;
        co_await recv_onehot_shares_from_P2(serverSocket, e_j_share, args.numItems);
        
        // Receive Beaver triples from P2
        std::vector<uint32_t> a, b, c;
        co_await recv_beaver_triples_from_P2(serverSocket, a, b, c, args.numFeatures);

        // Receive vector-scalar triples from P2
        std::vector<uint32_t> A, B, C;
        co_await recv_vector_scalar_triples_from_P2(serverSocket, A, B, C, args.numFeatures);

        // Load user shares
        std::vector<uint32_t> Ub;
        if (!read_row_by_index(ubPath, qe.i, args.numFeatures, Ub)) {
            std::cerr << "Failed to read U share row " << qe.i << std::endl;
            break;
        }
        
        // Simple item vector lookup using one-hot vector shares
        std::vector<uint32_t> Vjb = co_await item_lookup(
            otherPartySocket, vbPath, e_j_share, args.numItems, args.numFeatures);

        // Compute MPC dot product
        uint32_t dot_product_share = co_await mpc_dot_product(otherPartySocket, Ub, Vjb, a, b, c, args.numFeatures);
        
        // DEBUG: Print dot product shares
        std::cout << "[DEBUG] Query " << (query_count + 1) << " - User " << qe.i << " Item " << qe.j0 << ":" << std::endl;
#ifdef ROLE_p0
        std::cout << "[DEBUG] P0 dot product share: " << dot_product_share << std::endl;
#else
        std::cout << "[DEBUG] P1 dot product share: " << dot_product_share << std::endl;
#endif
        
        // Exchange dot product shares for reconstruction (debugging only)
        uint32_t other_dot_share;
        co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(&dot_product_share, sizeof(uint32_t)), use_awaitable);
        co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(&other_dot_share, sizeof(uint32_t)), use_awaitable);
        uint32_t reconstructed_dot_product = dot_product_share + other_dot_share;
        std::cout << "[DEBUG] Reconstructed dot product: " << reconstructed_dot_product << std::endl;
        
        // Compute delta shares
        uint32_t delta_share = compute_delta_share(dot_product_share);
        
        // DEBUG: Print delta shares
#ifdef ROLE_p0
        std::cout << "[DEBUG] P0 delta share: " << delta_share << std::endl;
#else
        std::cout << "[DEBUG] P1 delta share: " << delta_share << std::endl;
#endif
        
        // Exchange delta shares for reconstruction (debugging only)
        uint32_t other_delta_share;
        co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(&delta_share, sizeof(uint32_t)), use_awaitable);
        co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(&other_delta_share, sizeof(uint32_t)), use_awaitable);
        uint32_t reconstructed_delta = delta_share + other_delta_share;
        std::cout << "[DEBUG] Reconstructed delta: " << reconstructed_delta << std::endl;
        
        // Compute v[j]·δ
        std::vector<uint32_t> vj_delta_share = co_await mpc_vector_scalar_multiply(otherPartySocket, Vjb, delta_share, A, B, C, args.numFeatures);
        
        // DEBUG: Print vector-scalar multiplication shares
        std::cout << "[DEBUG] v[j]·δ shares (first 3 components):" << std::endl;
#ifdef ROLE_p0
        std::cout << "[DEBUG] P0 vj_delta_share: ";
#else
        std::cout << "[DEBUG] P1 vj_delta_share: ";
#endif
        for (size_t i = 0; i < std::min<size_t>(3, vj_delta_share.size()); ++i) {
            std::cout << vj_delta_share[i] << " ";
        }
        std::cout << std::endl;
        
        // Exchange vector shares for reconstruction (debugging only)
        std::vector<uint32_t> other_vj_delta_share(args.numFeatures);
        co_await boost::asio::async_write(otherPartySocket, boost::asio::buffer(vj_delta_share), use_awaitable);
        co_await boost::asio::async_read(otherPartySocket, boost::asio::buffer(other_vj_delta_share), use_awaitable);
        std::cout << "[DEBUG] Reconstructed v[j]·δ (first 3 components): ";
        for (size_t i = 0; i < std::min<size_t>(3, args.numFeatures); ++i) {
            uint32_t reconstructed = vj_delta_share[i] + other_vj_delta_share[i];
            std::cout << reconstructed << " ";
        }
        std::cout << std::endl;
        
        // Update user profile with synchronization
        co_await update_user_profile_in_file_sync(otherPartySocket, ubPath, qe.i, Ub, vj_delta_share, args.numFeatures);
 
        std::cout << "Updated user " << qe.i << " profile" << std::endl;
        query_count++;
    }

    co_return;
}

int main(int argc, char* argv[]) {
    cout.setf(ios::unitbuf);
    string ubPath;
    string vbPath;
    Args args;
    
    try {
        args = parseArgs(argc, argv);
        cout << "Args: m=" << args.numUsers
             << " items=" << args.numItems
             << " features=" << args.numFeatures
             << " queries=" << args.numQueries << endl;

#ifdef ROLE_p0
        ubPath = "U0.txt";
        vbPath = "V0.txt";
#else
        ubPath = "U1.txt";
        vbPath = "V1.txt";
#endif

        ifstream qin("queries.txt");
        if (!qin.is_open()) {
            cerr << "Failed to open queries.txt" << endl;
            return 2;
        }

    } catch (const exception& e) {
        cerr << "Argument error: " << e.what() << endl;
        return 2;
    }
    
    boost::asio::io_context io_context(1);
    co_spawn(io_context, run(io_context, args, ubPath, vbPath), boost::asio::detached);
    io_context.run();
    return 0;
}