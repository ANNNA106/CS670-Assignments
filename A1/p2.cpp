#include "common.hpp"
#include <boost/asio.hpp>
#include <iostream>
#include <vector>
#include <fstream>
#include <string>

using boost::asio::ip::tcp;

// Generate and send one-hot vector shares for private item selection
static boost::asio::awaitable<void> send_onehot_vector_shares(
    tcp::socket& socket_p0, 
    tcp::socket& socket_p1,
    uint32_t num_items,
    uint32_t j0, uint32_t j1) 
{
    // Calculate the target item index: j = j0 + j1 (mod n)
    uint32_t j = (j0 + j1) % num_items;
    
    std::cout << "P2 generating one-hot vector shares for item " << j << " (from j0=" << j0 << ", j1=" << j1 << ")" << std::endl;
    
    // Create one-hot vector e_j at position j
    std::vector<uint32_t> e_j(num_items, 0);
    e_j[j] = 1;
    
    // Create additive shares for e_j
    std::vector<uint32_t> e_j0(num_items), e_j1(num_items);
    for (uint32_t i = 0; i < num_items; ++i) {
        const uint32_t val = e_j[i];
        const uint32_t r = random_uint32();
        e_j0[i] = r;
        e_j1[i] = val - r;  // mod 2^32
    }

    // Send e_j shares to P0
    std::cout << "P2 sending one-hot vector shares to P0..." << std::endl;
    co_await boost::asio::async_write(socket_p0, boost::asio::buffer(e_j0), boost::asio::use_awaitable);

    // Send e_j shares to P1
    std::cout << "P2 sending one-hot vector shares to P1..." << std::endl;
    co_await boost::asio::async_write(socket_p1, boost::asio::buffer(e_j1), boost::asio::use_awaitable);
    
    // Verification
    std::cout << "P2 verification - one-hot vector shares created for position " << j << std::endl;
}

// Generate and send Beaver triples for secure dot product computation
static boost::asio::awaitable<void> send_beaver_multiplication_triples(
    tcp::socket& socket_p0, 
    tcp::socket& socket_p1,
    uint32_t k) 
{
    std::cout << "P2 generating " << k << " Beaver triples..." << std::endl;
    
    // Generate k Beaver triples (a, b, c) where c = a * b
    std::vector<uint32_t> a0(k), a1(k), b0(k), b1(k), c0(k), c1(k);
    
    for (uint32_t i = 0; i < k; ++i) {
        // kept small for testing
        uint32_t a = random_uint32() % 64;
        uint32_t b = random_uint32() % 64;
        uint32_t c = a * b;  
        
        // shares
        uint32_t ra = random_uint32();
        uint32_t rb = random_uint32();
        uint32_t rc = random_uint32();
        
        a0[i] = ra;
        a1[i] = a - ra; 
        b0[i] = rb;
        b1[i] = b - rb;
        c0[i] = rc;
        c1[i] = c - rc;
    }

    // Send P0's shares
    std::cout << "P2 sending Beaver triples to P0..." << std::endl;
    co_await boost::asio::async_write(socket_p0, boost::asio::buffer(a0), boost::asio::use_awaitable);
    co_await boost::asio::async_write(socket_p0, boost::asio::buffer(b0), boost::asio::use_awaitable);
    co_await boost::asio::async_write(socket_p0, boost::asio::buffer(c0), boost::asio::use_awaitable);

    // Send P1's shares
    std::cout << "P2 sending Beaver triples to P1..." << std::endl;
    co_await boost::asio::async_write(socket_p1, boost::asio::buffer(a1), boost::asio::use_awaitable);
    co_await boost::asio::async_write(socket_p1, boost::asio::buffer(b1), boost::asio::use_awaitable);
    co_await boost::asio::async_write(socket_p1, boost::asio::buffer(c1), boost::asio::use_awaitable);
    
    std::cout << "P2 sent " << k << " Beaver triples successfully" << std::endl;
}

// Generate and send vector-scalar multiplication triples for secure profile updates
static boost::asio::awaitable<void> send_vector_scalar_multiplication_triples(
    tcp::socket& socket_p0, 
    tcp::socket& socket_p1,
    uint32_t k) 
{
    std::cout << "P2 generating vector-scalar triples for k=" << k << "..." << std::endl;
    
    // Generate vector-scalar triples (A_vec, B_scalar, C_vec) where C_vec[i] = A_vec[i] * B_scalar
    std::vector<uint32_t> A0(k), A1(k), B0_vec(1), B1_vec(1), C0(k), C1(k);
    
    // Generate random scalar B
    uint32_t B = random_uint32() % 64;  // Keep small for testing
    uint32_t rB = random_uint32();
    B0_vec[0] = rB;
    B1_vec[0] = B - rB;
    
    for (uint32_t i = 0; i < k; ++i) {
        // Generate random A[i] and compute C[i] = A[i] * B
        uint32_t A = random_uint32() % 64;  // Keep small for testing
        uint32_t C = A * B;
        
        // Split into shares
        uint32_t rA = random_uint32();
        uint32_t rC = random_uint32();
        
        A0[i] = rA;
        A1[i] = A - rA;
        C0[i] = rC;
        C1[i] = C - rC;
        
        // Verification
        uint32_t A_check = A0[i] + A1[i];
        uint32_t B_check = B0_vec[0] + B1_vec[0];
        uint32_t C_check = C0[i] + C1[i];
        if (A_check != A || B_check != B || C_check != C) {
            std::cout << "Vector-scalar triple " << i << " verification failed!" << std::endl;
        }
    }

    // Send P0's shares
    std::cout << "P2 sending vector-scalar triples to P0..." << std::endl;
    co_await boost::asio::async_write(socket_p0, boost::asio::buffer(A0), boost::asio::use_awaitable);
    co_await boost::asio::async_write(socket_p0, boost::asio::buffer(B0_vec), boost::asio::use_awaitable);
    co_await boost::asio::async_write(socket_p0, boost::asio::buffer(C0), boost::asio::use_awaitable);

    // Send P1's shares
    std::cout << "P2 sending vector-scalar triples to P1..." << std::endl;
    co_await boost::asio::async_write(socket_p1, boost::asio::buffer(A1), boost::asio::use_awaitable);
    co_await boost::asio::async_write(socket_p1, boost::asio::buffer(B1_vec), boost::asio::use_awaitable);
    co_await boost::asio::async_write(socket_p1, boost::asio::buffer(C1), boost::asio::use_awaitable);
    
    std::cout << "P2 sent vector-scalar triples successfully" << std::endl;
}

int main(int argc, char* argv[]) {
    try {
        Args args = parseArgs(argc, argv);
        std::cout << "P2 Arguments: m=" << args.numUsers
                  << " items=" << args.numItems
                  << " features=" << args.numFeatures
                  << " queries=" << args.numQueries << std::endl;

        boost::asio::io_context io_context;

        // Create acceptor for incoming connections
        tcp::acceptor acceptor(io_context, tcp::endpoint(tcp::v4(), 9002));
        std::cout << "P2 listening on port 9002..." << std::endl;

        // Accept connections from P0 and P1
        tcp::socket socket_p0(io_context);
        std::cout << "P2 waiting for P0 connection..." << std::endl;
        acceptor.accept(socket_p0);
        std::cout << "P2 accepted connection from P0" << std::endl;

        tcp::socket socket_p1(io_context);
        std::cout << "P2 waiting for P1 connection..." << std::endl;
        acceptor.accept(socket_p1);
        std::cout << "P2 accepted connection from P1" << std::endl;
        
        // Process queries
        boost::asio::co_spawn(io_context,
            [&]() -> boost::asio::awaitable<void> {
                // Read queries to get target item indices
                std::ifstream qin("queries.txt");
                if (!qin.is_open()) {
                    std::cerr << "P2: Failed to open queries.txt" << std::endl;
                    co_return;
                }
                
                std::string header;
                std::cout << "P2 processing queries..." << std::endl;
                
                for (uint32_t i = 0; i < args.numQueries; ++i) {
                    // Read query to get j0 and j1 shares
                    std::string line;
                    if (!std::getline(qin, line) || line.empty()) {
                        std::cout << "P2: No more queries to process" << std::endl;
                        break;
                    }
                    
                    std::stringstream ss(line);
                    uint32_t user_idx, j0, j1;
                    if (!(ss >> user_idx >> j0 >> j1)) {
                        std::cerr << "P2: Invalid query format: " << line << std::endl;
                        continue;
                    }
                    
                    std::cout << "P2 processing query " << i << ": user=" << user_idx 
                              << " j0=" << j0 << " j1=" << j1 << std::endl;
                    
                    // Send one-hot vector shares for this query
                    co_await send_onehot_vector_shares(socket_p0, socket_p1, args.numItems, j0, j1);
                    
                    // Send Beaver triples for secure multiplication
                    co_await send_beaver_multiplication_triples(socket_p0, socket_p1, args.numFeatures);
                    
                    // Send vector-scalar triples for secure vector-scalar multiplication
                    co_await send_vector_scalar_multiplication_triples(socket_p0, socket_p1, args.numFeatures);
                    
                    std::cout << "P2 completed query " << i << std::endl;
                }
                
                std::cout << "P2 finished processing all queries" << std::endl;
                co_return;
            },
            boost::asio::detached
        );

        io_context.run();

    } catch (std::exception& e) {
        std::cerr << "Exception in P2: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}