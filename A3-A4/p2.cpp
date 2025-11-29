 #include "common.hpp"

// Run multiple coroutines in parallel
template <typename... Fs>
void run_in_parallel(boost::asio::io_context& io, Fs&&... funcs) {
    (boost::asio::co_spawn(io, funcs, boost::asio::detached), ...);
}

awaitable<void> provide_du_atallah_dot_product_values(tcp::socket& sock0, tcp::socket& sock1, size_t vec_size) {
    std::vector<int64_t> X0(vec_size), Y0(vec_size), X1(vec_size), Y1(vec_size);
    for (size_t i = 0; i < vec_size; ++i) {
        X0[i] = random_int8();
        Y0[i] = random_int8();
        X1[i] = random_int8();
        Y1[i] = random_int8();
    }
    int64_t alpha = random_int8();

    // Send to P0
    co_await send_vector(sock0, X0);
    co_await send_vector(sock0, Y0);
    co_await send_value(sock0, vec_dot_product(X0, Y1) + alpha);

    // Send to P1
    co_await send_vector(sock1, X1);
    co_await send_vector(sock1, Y1);
    co_await send_value(sock1, vec_dot_product(X1, Y0) - alpha);
}

awaitable<void> provide_du_atallah_scalar_vec_mul_values(tcp::socket& sock0, tcp::socket& sock1, size_t vec_size) {
    int64_t X0 = random_int8();
    int64_t X1 = random_int8();
    std::vector<int64_t> Y0(vec_size), Y1(vec_size), alpha(vec_size);
    for (size_t i = 0; i < vec_size; ++i) {
        Y0[i] = random_int8();
        Y1[i] = random_int8();
        alpha[i] = random_int8();
    }

    // Send to P0
    co_await send_value(sock0, X0);
    co_await send_vector(sock0, Y0);
    co_await send_vector(sock0, vec_add(vec_scalar_mul(Y0, X1), alpha));

    // // Send to P1
    co_await send_value(sock1, X1);
    co_await send_vector(sock1, Y1);
    co_await send_vector(sock1, vec_sub(vec_scalar_mul(Y1, X0), alpha));
}

// Send a number to a client
boost::asio::awaitable<void> handle_client(tcp::socket sock0, tcp::socket sock1, uint32_t m, uint32_t n, uint32_t k, uint32_t q) {
    std::cout << "P2: Starting session for " << q << " queries." << std::endl;
    for (uint32_t i = 0; i < q; ++i) {
        // Rotation Trick material
        int64_t a = random_uint32() % n;
        std::vector<int64_t> e_a(n, 0); e_a[a] = 1;
        std::vector<int64_t> r0(n);
        for(uint32_t j=0; j<n; ++j) r0[j] = random_int8();
        std::vector<int64_t> r1 = vec_sub(e_a, r0);
        int64_t a0 = random_int32();

        co_await send_value(sock0, a0);
        co_await send_vector(sock0, r0);
        co_await send_value(sock1, a - a0);
        co_await send_vector(sock1, r1);

        // Material for k dot products (to get v_j)
        for (uint32_t f = 0; f < k; f++) {
            co_await provide_du_atallah_dot_product_values(sock0, sock1, n);
        }

        // Material for the main <u_i, v_j> dot product
        co_await provide_du_atallah_dot_product_values(sock0, sock1, k);

        // Material for the v_j * <u_i, v_j> scalar-vec mult for user progile update
        co_await provide_du_atallah_scalar_vec_mul_values(sock0, sock1, k);
        
        // Material for the u_i * (1 - <u_i, v_j>) scalar-vec mult for item profile update
        co_await provide_du_atallah_scalar_vec_mul_values(sock0, sock1, k);
    }
    std::cout << "P2: Session finished." << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc != 5) {
        std::cerr << "Usage: " << argv[0] << " <m> <n> <k> <q>" << std::endl; return 1;
    }
    uint32_t m = std::stoull(argv[1]);
    uint32_t n = std::stoull(argv[2]);
    uint32_t k = std::stoull(argv[3]);
    uint32_t q = std::stoull(argv[4]);

    try {
        boost::asio::io_context io_context;
        tcp::acceptor acceptor(io_context, tcp::endpoint(tcp::v4(), 9002));
        std::cout << "P2: Waiting for P0 on port 9002..." << std::endl;
        tcp::socket socket_p0 = acceptor.accept();
        std::cout << "P2: P0 connected." << std::endl;
        std::cout << "P2: Waiting for P1 on port 9002..." << std::endl;
        tcp::socket socket_p1 = acceptor.accept();
        std::cout << "P2: P1 connected." << std::endl;
        
        co_spawn(io_context, handle_client(std::move(socket_p0), std::move(socket_p1), m, n, k, q), detached);
        io_context.run();
    } catch (std::exception& e) {
        std::cerr << "Exception in P2: " << e.what() << "\n";
    }
}