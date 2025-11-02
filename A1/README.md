# Secure Multi-Party Computation for Matrix Profile Updates

This project implements a secure multi-party computation (MPC) protocol for privately updating user profiles based on item interactions, using additive secret sharing and Beaver triples for secure multiplication.

## Project Overview

The system enables two parties (P0 and P1) to jointly compute user profile updates without revealing their private data, with the help of a trusted dealer (P2). The computation follows the update rule: `u[i] = u[i] + v[j] * (1 - u[i]·v[j])` where `u[i]` is a user profile and `v[j]` is an item profile.

## Architecture

- **P0 & P1**: Computing parties holding secret shares of user and item matrices
- **P2**: Trusted dealer generating cryptographic material (Beaver triples, one-hot vectors)
- **Verification**: End-to-end correctness verification of computed results


### Prerequisites
- Docker and Docker Compose
- Big RAM recommended for larger datasets

### Running the System

1. **Clone and navigate to the project directory:**
```bash
cd /path/to/cs670-25-Monsoon/A1
```

2. **Build and run the complete MPC pipeline:**
```bash
docker compose build
docker compose up
```

This will sequentially execute:
- Data generation with secret sharing
- P2 (trusted dealer) startup and cryptographic material distribution
- P0 and P1 (computing parties) secure computation with debugging output
- Comprehensive result verification with detailed correctness checks

3. **Check results:**
The system will output:
- Detailed debugging information showing secret shares and reconstructed values
- Verification results confirming computational correctness
- Final status: "ALL UPDATES VERIFIED CORRECTLY!" for successful execution

### Configuration

Modify parameters in `docker-compose.yml`:
```yaml
command: ["sh", "-c", "exec /app/gen -users 10 -items 10 -features 8 -queries 20"]
```

Parameters (supports both old and new flag formats):
- `-users` or `-m`: Number of users (default: 10)
- `-items` or `-n`: Number of items (default: 10) 
- `-features` or `-k`: Number of features (default: 8)
- `-queries` or `-q`: Number of queries (default: 20)

### Performance Optimization for Large Query Sets

**Important:** For large numbers of queries (e.g., 1000+ queries), it's recommended to **disable the verification service** to improve performance and reduce memory usage:

1. **Comment out the verify service** in `docker-compose.yml`:
   ```yaml
   # verify:
   #   build: .
   #   container_name: verify
   #   command: ["sh", "-c", "sleep 5 && exec /app/verify -users 10 -items 10 -features 8 -queries 1000"]
   #   depends_on:
   #     p0:
   #       condition: service_completed_successfully
   #     p1:
   #       condition: service_completed_successfully
   #   volumes:
   #     - ./output:/app/output:rw
   #   working_dir: /app/output
   ```

2. **Also remove the dependency** on verify service from P0:
   ```yaml
   p0:
     # ... other config ...
     depends_on:
       - gen
       - p2
       - p1
     # Remove: condition: service_completed_successfully dependencies
   ```

3. **Run the system normally:**
   ```bash
   docker compose up
   ```

**Why disable verification for large queries:**
- **Memory efficiency**: Verification stores all intermediate results for comparison
- **Faster execution**: Skip the computational overhead of re-computing all operations
- **Resource optimization**: Reduce Docker container memory usage

**Note:** The MPC computation itself remains fully secure and correct even without verification. The verify service is primarily for development and testing purposes.

### Debugging Output

The system provides comprehensive debugging information showing secret shares and reconstructed values for verification purposes:

**For each query, the system displays:**
- Secret shares of P0 and P1 for dot product computation
- Reconstructed dot product values (debugging only)
- Secret shares for delta computation (δ = 1 - u[i]·v[j])
- Reconstructed delta values (debugging only)
- Secret shares for vector-scalar multiplication (v[j]·δ)
- Reconstructed vector-scalar products (debugging only)
- User profile updates showing before/after states

**Example debugging output:**
```
[DEBUG] Query 1 - User 7 Item 8:
[DEBUG] P0 dot product share: 3500829181
[DEBUG] P1 dot product share: 1443738049
[DEBUG] Reconstructed dot product: 649599934
[DEBUG] P0 delta share: 794138115
[DEBUG] P1 delta share: 2851229248
[DEBUG] Reconstructed delta: 3645367363
[DEBUG] P0 vj_delta_share: 1028938644 167190726 148646863
[DEBUG] P1 vj_delta_share: 1103035309 2866615395 1731094855
[DEBUG] Reconstructed v[j]·δ (first 3 components): 2131973953 3033806121 1879741718
[DEBUG] P0 User 7 profile update (first 3 features):
[DEBUG] P0 Before: 3792772636 3332367349 2924215439
[DEBUG] P0 After:  526743984 3499558075 3072862302
```

**Note:** The debugging output is for verification and development purposes only. In a production deployment, this output should be disabled to maintain privacy. For large query sets (1000+ queries), consider disabling debugging output to improve performance and reduce log volume.

## File Structure

```
├── gen_queries.cpp     # Data generation and secret sharing
├── p2.cpp             # Trusted dealer (Beaver triples, one-hot vectors)
├── pB.cpp             # Computing parties P0/P1 implementation
├── verify.cpp         # End-to-end verification
├── common.hpp         # Common utilities and argument parsing
├── docker-compose.yml # Container orchestration
├── Dockerfile         # Build configuration
└── output/           # Generated data files
```

## Generated Files

- `U.txt`, `V.txt`: Original user and item matrices (for verification)
- `U0.txt`, `U1.txt`: Secret shares of user matrix (for P0 and P1)
- `V0.txt`, `V1.txt`: Secret shares of item matrix (for P0 and P1)
- `queries.txt`: Query file (user_id, item_share0, item_share1)

---

## Technical Report

### 1. Secret-Sharing Implementation

#### Additive Secret Sharing Scheme

Our implementation uses **additive secret sharing** over the ring Z_{2^32}, where each secret value `x` is split into two random shares:

```
x = x₀ + x₁ (mod 2³²)
```

- **Share Generation**: For each matrix element `x`, generate random `r`, set `x₀ = r` and `x₁ = x - r`
- **Reconstruction**: Parties exchange shares to compute `x = x₀ + x₁ (mod 2³²)`
- **Security**: Each individual share is uniformly random and reveals nothing about the secret

#### Matrix Partitioning

- **User Matrix U**: Split into `U₀` (held by P0) and `U₁` (held by P1)
- **Item Matrix V**: Split into `V₀` (held by P0) and `V₁` (held by P1)
- **Query Privacy**: Item indices are secret-shared as `j = j₀ + j₁ (mod n)`

### 2. Secure Inner Product Computation

#### Beaver Triple Protocol

Inner products `u[i]·v[j]` are computed using **Beaver triples** - a fundamental primitive for secure multiplication:

**Beaver Triple**: Triplet `(a, b, c)` where `c = a × b`, with each party holding additive shares.

**Protocol Steps:**
1. **Mask Computation**: Each party computes `e = u - a` and `d = v - b`
2. **Communication Round 1**: Parties exchange masked values `e` and `d`
3. **Reconstruction**: Both parties reconstruct `e` and `d` by adding shares
4. **Local Computation**: Compute dot product share using Beaver's formula:
   ```
   [u·v] = [c] + d×[a] + e×[b] + δ_{P0}×(e×d)
   ```
   where `δ_{P0} = 1` for P0 and `0` for P1.

**Security Properties:**
- Masked values `e, d` are uniformly random due to random Beaver triple shares
- No information about original `u, v` is revealed during communication
- Only requires **1 communication round** per multiplication

#### Private Item Selection

Item lookup using **one-hot vector encoding**:
1. P2 creates one-hot vector `e_j` with `1` at target position `j`
2. Shares `e_j` between P0 and P1 using additive secret sharing
3. Parties reconstruct item index and locally access corresponding item vector shares
4. Result: Each party obtains their share of `v[j]` without revealing `j`

### 3. Secure Profile Updates

#### Delta Computation
The update factor `δ = 1 - u[i]·v[j]` is computed by:
- P0 computes: `δ₀ = 0 - dot_product₀`  
- P1 computes: `δ₁ = 1 - dot_product₁`
- Property: `δ₀ + δ₁ = 1 - (dot_product₀ + dot_product₁) = 1 - u[i]·v[j]`

#### Vector-Scalar Multiplication
Computing `v[j] × δ` securely using additional Beaver triples `(A, B, C)` where `C[i] = A[i] × B`:

**Protocol:**
1. **Masking**: Compute `D = v - A` and `E = δ - B`
2. **Communication**: Exchange and reconstruct `D, E`  
3. **Computation**: Each party computes share of result:
   ```
   [v×δ][i] = [C][i] + E×[A][i] + D[i]×[B] + δ_{P0}×(D[i]×E)
   ```

#### Synchronized File Updates
- **Challenge**: Both parties must update the same matrix row consistently
- **Solution**: Three-phase synchronization protocol:
  1. Sync before reading current state
  2. Sync before writing updates  
  3. Sync after writing completion
- **Result**: Atomic updates preventing race conditions and ensuring consistency

#### Protocol Synchronization
A critical aspect of our implementation is ensuring that P2's cryptographic material generation matches the consumption order by P0 and P1. The protocol follows a specific sequence:
1. **One-hot vector shares**: For private item selection
2. **Beaver triples**: For secure dot product computation  
3. **Vector-scalar triples**: For secure profile updates

This ordering is essential for protocol correctness and verification success.

### 4. Communication Complexity and Efficiency

#### Communication Rounds Per Query
1. **Setup Phase**: Beaver triple distribution (P2 → P0, P1)
2. **Item Lookup**: One-hot vector reconstruction (1 round between P0, P1)
3. **Dot Product**: Masked value exchange (1 round between P0, P1)  
4. **Vector-Scalar Multiply**: Masked value exchange (1 round between P0, P1)
5. **File Synchronization**: 3 sync rounds between P0, P1

**Total: 6 communication rounds per query**

#### Data Complexity
- **Per Query Communication**: `O(k)` where `k` is feature dimension
  - Dot product: `2k` field elements (masked `u, v`)
  - Vector-scalar: `k+1` field elements (masked vector + scalar)
  - Synchronization: `O(1)` sync signals
- **Total Per Query**: `~3k` field elements between computing parties

#### Preprocessing Requirements  
- **Beaver Triples**: `k` triples per query for dot products
- **Vector-Scalar Triples**: `k` triples per query for updates
- **One-hot Shares**: `n` shares per query for item selection
- **Storage**: `O(mk + nk)` for matrix shares

#### Efficiency Optimizations
1. **Batch Processing**: All cryptographic material generated upfront by P2
2. **Pipelined Execution**: P2 can generate next query's material while P0/P1 compute current query
3. **Memory Efficiency**: Streaming file I/O for large matrices
4. **Network Optimization**: Async I/O using Boost.Asio coroutines

#### Scalability Analysis
- **Computation**: `O(k)` per query (dominated by dot products)  
- **Communication**: `O(k)` per query between computing parties
- **Storage**: `O(mk + nk)` total for secret shares
- **Preprocessing**: `O(qk)` Beaver triples for `q` queries

The system achieves **constant-round complexity** per query with **linear communication** in feature dimension, making it practical for moderate-scale recommendation systems while preserving strong privacy guarantees.

### 5. Security Properties and Implementation Details

#### Enhanced Argument Parsing
The system supports flexible command-line argument parsing with backward compatibility:
- **New descriptive flags**: `-users`, `-items`, `-features`, `-queries`
- **Legacy support**: `-m`, `-n`, `-k`, `-q` (for backward compatibility)
- **Error handling**: Clear error messages for unknown or missing arguments

#### Variable Naming and Code Clarity
Recent improvements include enhanced variable naming for better code maintainability:
- **Socket variables**: `otherPartySocket` (clearer than `peer_sock`)
- **Share variables**: `Ub`, `Vjb` (clearer than `u_share`, `vj_share`) 
- **Function names**: Descriptive function names like `send_beaver_triples`, `send_vector_scalar_triples`

#### Debug Output and Verification
The implementation includes comprehensive debugging output showing:
- **Secret shares**: Both P0 and P1 shares for all intermediate computations
- **Reconstructed values**: Complete values reconstructed from shares (for debugging only)
- **Profile updates**: Before and after states of user profiles
- **Protocol flow**: Clear indication of computation progress and query processing

#### Security Properties
- **Semi-Honest Security**: Secure against parties that follow protocol but try to learn private information
- **Perfect Privacy**: Individual shares are uniformly random and reveal no information about secrets  
- **Correctness**: Comprehensive verification confirms all computations produce mathematically correct results
- **Robustness**: Multi-level synchronization prevents race conditions and inconsistent state
- **Protocol Integrity**: Strict ordering of cryptographic material ensures verification success

This implementation demonstrates a practical approach to privacy-preserving collaborative filtering while maintaining computational efficiency and strong security guarantees.
