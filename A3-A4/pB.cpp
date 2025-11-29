#include "common.hpp"
#include <fstream> 
#include <iomanip>

#if !defined(ROLE_p0) && !defined(ROLE_p1)
#error "ROLE must be defined as ROLE_p0 or ROLE_p1"
#endif

#ifdef ROLE_p0
const int ROLE = 0;
const char* ROLE_STR = "P0";
#else
const int ROLE = 1;
const char* ROLE_STR = "P1";
#endif

awaitable<tcp::socket> setup_server_connection(boost::asio::io_context& io_context, tcp::resolver& resolver) {
    tcp::socket sock(io_context);
    auto endpoints_p2 = resolver.resolve("p2", "9002");
    co_await boost::asio::async_connect(sock, endpoints_p2, use_awaitable);
    co_return sock;
}

awaitable<tcp::socket> setup_peer_connection(boost::asio::io_context& io_context, tcp::resolver& resolver) {
    tcp::socket sock(io_context);
#ifdef ROLE_p0
    auto endpoints_p1 = resolver.resolve("p1", "9001");
    std::cout << ROLE_STR << ": Connecting to P1 at p1:9001..." << std::endl;
    co_await boost::asio::async_connect(sock, endpoints_p1, use_awaitable);
#else
    tcp::acceptor acceptor(io_context, tcp::endpoint(tcp::v4(), 9001));
    std::cout << ROLE_STR << ": Waiting for P0 on port 9001..." << std::endl;
    sock = co_await acceptor.async_accept(use_awaitable);
#endif
    co_return sock;
}


awaitable<int64_t> secure_dot_product(std::vector<int64_t> x_b, std::vector<int64_t> y_b, tcp::socket& peer_sock, tcp::socket& p2_sock) {
    std::vector<int64_t> X_b = co_await recv_vector(p2_sock);
    std::vector<int64_t> Y_b = co_await recv_vector(p2_sock);
    int64_t C_b = co_await recv_value(p2_sock);

    std::vector<int64_t> D_b = vec_add(x_b, X_b);
    std::vector<int64_t> E_b = vec_add(y_b, Y_b);

    std::vector<int64_t> D_other, E_other;
    if(ROLE == 1) {
        co_await send_vector(peer_sock, D_b);
        co_await send_vector(peer_sock, E_b);
        D_other = co_await recv_vector(peer_sock);
        E_other = co_await recv_vector(peer_sock);
    } else {
        D_other = co_await recv_vector(peer_sock);
        E_other = co_await recv_vector(peer_sock);
        co_await send_vector(peer_sock, D_b);
        co_await send_vector(peer_sock, E_b);
    }

    int64_t z_b = vec_dot_product(x_b, vec_add(y_b, E_other)) - vec_dot_product(Y_b, D_other) + C_b;

    co_return z_b;
}

awaitable<std::vector<int64_t>> secure_scalar_vec_mult(int64_t x_b, std::vector<int64_t> y_b, tcp::socket& peer_sock, tcp::socket& p2_sock) {
    int64_t X_b = co_await recv_value(p2_sock);
    std::vector<int64_t> Y_b = co_await recv_vector(p2_sock);
    std::vector<int64_t> C_b = co_await recv_vector(p2_sock);

    int64_t D_b = x_b + X_b;
    std::vector<int64_t> E_b = vec_add(y_b, Y_b);

    int64_t D_other;
    std::vector<int64_t> E_other;
    if (ROLE == 0) {
        co_await send_value(peer_sock, D_b);
        co_await send_vector(peer_sock, E_b);
        D_other = co_await recv_value(peer_sock);
        E_other = co_await recv_vector(peer_sock);
    } else {
        D_other = co_await recv_value(peer_sock);
        E_other = co_await recv_vector(peer_sock);
        co_await send_value(peer_sock, D_b);
        co_await send_vector(peer_sock, E_b);
    }
    
    co_return vec_add(vec_sub(vec_scalar_mul(vec_add(y_b, E_other), x_b), vec_scalar_mul(Y_b, D_other)), C_b);
}

awaitable<std::vector<int64_t>> get_vj_shares(int64_t j_b, const std::vector<std::vector<int64_t>>& V_b, tcp::socket& peer_sock, tcp::socket& p2_sock) {
    uint32_t n = V_b.size();
    uint32_t k = V_b[0].size();
    
    int64_t a_b = co_await recv_value(p2_sock);
    std::vector<int64_t> r_b = co_await recv_vector(p2_sock);

    int64_t diff_b = j_b - a_b;
    int64_t diff_other;
    if(ROLE == 1) {
        co_await send_value(peer_sock, diff_b);
        diff_other = co_await recv_value(peer_sock);
    } else {
        diff_other = co_await recv_value(peer_sock);
        co_await send_value(peer_sock, diff_b);
    }

    uint32_t d;
    int64_t diff_recon = diff_b + diff_other;
    if(diff_recon >= 0) {
        d = diff_recon % n;
    } else {
        d = (n + (diff_recon % (int64_t)n)) % n;
    }

    std::vector<int64_t> e_j_b = r_b;
    std::rotate(e_j_b.begin(), e_j_b.begin() + (e_j_b.size() - d) % e_j_b.size(), e_j_b.end());

    std::vector<int64_t> v_j_b(k);
    for(uint32_t f=0; f < k; f++) {
        std::vector<int64_t> V_col_f(n);
        for(uint32_t row=0; row < n; ++row) {
            V_col_f[row] = V_b[row][f];
        }
        v_j_b[f] = co_await secure_dot_product(V_col_f, e_j_b, peer_sock, p2_sock);
    }
    
    co_return v_j_b;
}

awaitable<void> run(boost::asio::io_context& io_context, uint32_t m, uint32_t n, uint32_t k, uint32_t q) {
    tcp::resolver resolver(io_context);

    tcp::socket server_sock = co_await setup_server_connection(io_context, resolver);
    std::cout << ROLE_STR << ": Connected to P2." << std::endl;

    tcp::socket peer_sock = co_await setup_peer_connection(io_context, resolver);
    std::cout << ROLE_STR << ": Peer connection established." << std::endl;

    ShareMat U_b(m, ShareVec(k));
    ShareMat V_b(n, ShareVec(k));

    for (uint32_t i = 0; i < m; i++) {
        for (uint32_t j = 0; j < k; j++) {
            U_b[i][j] = random_int8();
            std::cout << ": U[" << i << "][" << j << "] = " << U_b[i][j] << " ";
        }
        std::cout << std::endl;
    }
    for (uint32_t i = 0; i < n; i++) {
        for (uint32_t j = 0; j < k; j++) {
            V_b[i][j] = random_int8();
            std::cout << ": V[" << i << "][" << j << "] = " << V_b[i][j] << " ";
        }
        std::cout << std::endl;
    }
    std::cout << ROLE_STR << ": Initialised U and V matrices." << std::endl;

    std::vector<Query> queries = read_queries(std::string("/app/data/queries_p") + std::to_string(ROLE) + ".bin");
    std::cout << ROLE_STR << ": Loaded " << queries.size() << " queries." << std::endl;

    std::vector<double> user_times_s(queries.size());
    std::vector<double> item_times_s(queries.size());

    double total_user_update_time = 0.0;
    double total_item_update_time = 0.0;

    int query_index = 0;

    for(const auto& query: queries) {
        uint32_t i = query.user_index;
        int64_t j_b = query.item_share;
        DPFKey k_b = query.dpf_key;

        ShareVec U_b_row = U_b[i];

        auto user_start = std::chrono::high_resolution_clock::now();

        ShareVec V_b_row = co_await get_vj_shares(j_b, V_b, peer_sock, server_sock);
        
        // Compute <u_i, v_j>
        int64_t dot_product_b = co_await secure_dot_product(U_b_row, V_b_row, peer_sock, server_sock);
        
        // Compute v_j * <u_i, v_j>
        ShareVec V_mul_delta_b = co_await secure_scalar_vec_mult(dot_product_b, V_b_row, peer_sock, server_sock);
        
        // Update U_b[i] = U_b[i] + v_j - v_j * <u_i, v_j>
        U_b[i] = vec_sub(vec_add(U_b[i], V_b_row), V_mul_delta_b);

        std::cout << ROLE_STR << ": Updated U[" << i << "] = ";
        for (const auto& val : U_b[i]) {
            std::cout << val << " ";
        }
        std::cout << std::endl;

        // --- ASSIGNMENT 3: Item profile update ---
        
        auto user_end = std::chrono::high_resolution_clock::now();
        user_times_s[query_index] = (std::chrono::duration_cast<std::chrono::nanoseconds>(user_end - user_start).count());
        total_user_update_time += user_times_s[query_index];

        // v_j <- v_j + u_i * (1 - <u_i, v_j>)
        auto item_start = std::chrono::high_resolution_clock::now();
        
        // Compute share of (1 - <u_i, v_j>)
        int64_t one_minus_dot_b = ROLE - dot_product_b;
        
        // Compute shares of M = u_i * (1 - <u_i, v_j>)
        ShareVec M_b = co_await secure_scalar_vec_mult(one_minus_dot_b, U_b_row, peer_sock, server_sock);
        
        // M_b is a vector of size 'k'. We must run the DPF update 'k' times.
        for (uint32_t f = 0; f < k; ++f) {
            int64_t M_b_f = M_b[f];
            
            // We are using an ADDITIVE DPF, so FCW_b is an additive share of 0
            int64_t FCW_b_f = k_b.FCW;
            
            // Compute masked difference (M_b - FCW_b)
            int64_t masked_diff = M_b_f - FCW_b_f;
            
            // Exchange and compute new FCWm = M - FCW
            int64_t masked_other = co_await exchange_value(peer_sock, masked_diff, ROLE);
            int64_t FCW_m = masked_diff + masked_other;
            
            // Create a temporary key with the FCWm
            DPFKey k_b_f_modified = k_b;
            k_b_f_modified.FCW = FCW_m;
            
            // EvalFull now outputs an ADDITIVE share of the update vector
            std::vector<int64_t> V_col_f_update = EvalFull(k_b_f_modified, n);
            
            // V_b <- V_b + EvalFull(...)
            for(uint32_t r=0; r < n; ++r) {
                V_b[r][f] += V_col_f_update[r];
            }
        }
        std::cout << ROLE_STR << ": Updated V matrix: ";
        for(int r=0;r<n;r++){
            for(int c=0;c<n;c++){
                std::cout << "V[" << r << "]" << "[" << c <<"] = " << V_b[r][c] << " ";
            }
            std::cout << std::endl;
        }

        auto item_end = std::chrono::high_resolution_clock::now();
        item_times_s[query_index] = (std::chrono::duration_cast<std::chrono::nanoseconds>(item_end - item_start).count());
        total_item_update_time += item_times_s[query_index];

        query_index++;
    }

    std::cout << ROLE_STR << ": All queries processed." << std::endl;

    // --- ASSIGNMENT 4: EVALUATION ---
    if (ROLE == 0) {
        // P0 prints the final benchmark results
        double avg_user_time_s = (total_user_update_time / queries.size())  * 1e-9;
        double avg_item_time_s = (total_item_update_time / queries.size()) * 1e-9;
        
        std::cout << "\n--- ASSIGNMENT 4 BENCHMARK ---" << std::endl;
        std::cout << "Parameters: m=" << m << ", n=" << n << ", k=" << k << ", q=" << q << std::endl;
        std::cout << "Avg. User Profile Update Time: " << avg_user_time_s << " seconds" << std::endl;
        std::cout << "Avg. Item Profile Update Time: " << avg_item_time_s << " seconds" << std::endl;
        
        // WRITE TO CSV FOR PLOTTING
        std::string out_path = "/app/output/data_" + std::to_string(m) + "_" + std::to_string(n) + "_" + std::to_string(k) + "_" + std::to_string(q) + ".csv";
        std::ofstream csv_file(out_path);
        
        if (csv_file.is_open()) {
            // Write Metadata Header
            csv_file << "# m=" << m << ",n=" << n << ",k=" << k << ",q=" << q << "\n";
            // Write Columns
            csv_file << "query_index,user_update_time_s,item_update_time_s\n";
            csv_file << std::fixed << std::setprecision(9);
            // Write Data Points
            for (size_t i = 0; i < user_times_s.size(); ++i) {
                user_times_s[i] *= 1e-9;
                item_times_s[i] *= 1e-9;
                std::cout << "query:" << i << ",user_update_time:" << user_times_s[i] << ",item_update_time:" << item_times_s[i] << "\n";
                csv_file << i << "," << user_times_s[i] << "," << item_times_s[i] << "\n";
            }
            csv_file.close();
            std::cout << "P0: Written performance data to " << out_path << std::endl;
        } else {
            std::cerr << "P0: Failed to open " << out_path << " for writing!" << std::endl;
        }
    }
    
    co_return;
}

int main(int argc, char* argv[]) {
    if (argc != 5) {
        std::cerr << "Usage: " << argv[0] << " <m> <n> <k> <q>" << std::endl; return 1;
    }
    uint32_t m = std::stoull(argv[1]), n = std::stoull(argv[2]), k = std::stoull(argv[3]), q = std::stoull(argv[4]);

    std::cout.setf(std::ios::unitbuf); // auto-flush cout
    boost::asio::io_context io_context(1);
    co_spawn(io_context, run(io_context, m, n, k, q), 
        [&](std::exception_ptr e) {
            if (e) try { std::rethrow_exception(e); }
            catch (std::exception& ex) {
                std::cerr << ROLE_STR << " Coroutine error: " << ex.what() << std::endl;
            }
        });
    io_context.run();
    return 0;
}