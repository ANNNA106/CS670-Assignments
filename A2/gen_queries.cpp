#include <bits/stdc++.h>
using namespace std;

// PRG function output structure
struct PRGOut {
    uint64_t sL, sR;
    bool tL, tR;
};

// PRG function - generates pseudorandom outputs based on seed and advice bit
// the outputs are deterministic given the same seed and advice bit
PRGOut PRG(uint64_t s, bool t) {
    static const uint64_t CONST0 = 0x5A5A5A5A5A5A5A5AULL;
    static const uint64_t CONST1 = 0xA5A5A5A5A5A5A5A5ULL;
    std::mt19937_64 gen(s ^ (t ? CONST1 : CONST0));

    PRGOut out;
    out.sL = gen();
    out.sR = gen();
    out.tL = (gen() & 1);
    out.tR = (gen() & 1);
    return out;
}

// DPF key structure
struct DPFKey {
    uint64_t s;
    bool t;
    vector<uint64_t> cw_s;
    vector<pair<bool, bool> > cw_t; // <fL, fR>
    uint64_t cw_leaf;
};

// Generate a DPF key pair for point alpha and value M
pair<DPFKey, DPFKey> generateDPF(uint64_t alpha, uint64_t value, uint32_t n) {
    // Compute the number of levels in the DPF
    int L = log2(n);

    DPFKey k0, k1;
    k0.s = std::random_device{}();  k1.s = std::random_device{}();
    k0.t = 0;       k1.t = 1;
    k0.cw_s.resize(L);
    k1.cw_s.resize(L);
    k0.cw_t.resize(L);
    k1.cw_t.resize(L);

    // Initializing the seeds and advice bits for both keys
    uint64_t s0 = k0.s, s1 = k1.s;
    bool t0 = k0.t, t1 = k1.t;

    // Building the DPF tree level by level
    for (int lvl = 0; lvl < L; ++lvl) {
        bool alpha_bit = (alpha >> (L - 1 - lvl)) & 1;

        PRGOut out0 = PRG(s0, t0);
        PRGOut out1 = PRG(s1, t1);

        // Compute correction words
        uint64_t cw_s = alpha_bit ? (out0.sL ^ out1.sL) : (out0.sR ^ out1.sR);

        bool fL = out0.tL ^ out1.tL;
        bool fR = out0.tR ^ out1.tR;
        if (alpha_bit == 0) fL ^= 1;
        else                fR ^= 1;

        // Store correction words in both keys
        k0.cw_s[lvl] = k1.cw_s[lvl] = cw_s;
        k0.cw_t[lvl] = k1.cw_t[lvl] = {fL, fR};

        // Apply correction words if advice bit is set
        if (t0) { 
            out0.sL ^= cw_s; 
            out0.sR ^= cw_s;
            out0.tL ^= fL; 
            out0.tR ^= fR;
        }
        if (t1) { 
            out1.sL ^= cw_s; 
            out1.sR ^= cw_s;
            out1.tL ^= fL; 
            out1.tR ^= fR;
        }
        // Move to the next level based on the current bit of alpha
        if (alpha_bit == 0) {
            s0 = out0.sL;
            t0 = out0.tL;
            s1 = out1.sL;
            t1 = out1.tL;
        } else {
            s0 = out0.sR;
            t0 = out0.tR;
            s1 = out1.sR;
            t1 = out1.tR;
        }
    }
    // Final output correction
    uint64_t cw_leaf = s0 ^ s1 ^ value;
    k0.cw_leaf = k1.cw_leaf = cw_leaf;
    return {k0, k1};
}

// Evaluate DPF key at index
uint64_t evalDPF(const DPFKey &k, uint64_t index, uint32_t n) {
    int L = log2(n);
    // Traverse the DPF tree according to the index bits
    uint64_t s = k.s;
    bool t = k.t;

    for (int lvl = 0; lvl < L; ++lvl) {
        bool bit = (index >> (L - 1 - lvl)) & 1;
        PRGOut out = PRG(s, t);

        uint64_t sL = out.sL, sR = out.sR;
        bool tL = out.tL, tR = out.tR;

        // Apply correction words if advice bit is set
        if (t) {
            sL ^= k.cw_s[lvl];
            sR ^= k.cw_s[lvl];
            tL ^= k.cw_t[lvl].first;
            tR ^= k.cw_t[lvl].second;
        }

        // Move to next level
        if (bit == 0) { s = sL; t = tL; }
        else          { s = sR; t = tR; }
    }

    // Final output correction
    return s ^ k.cw_leaf;
}

// Full evaluation and verification
bool EvalFull(const DPFKey &k0, const DPFKey &k1, uint32_t n, uint64_t target, uint64_t value, vector<uint64_t>& outputs) {
    bool ok = true;

    for (uint64_t i = 0; i < n; ++i) {
        uint64_t out0 = evalDPF(k0, i, n);
        uint64_t out1 = evalDPF(k1, i, n);
        uint64_t out = out0 ^ out1;

        if (i == target) {
            out ^= k0.cw_leaf; // or k1.cw_leaf
            if (out != value) {
                ok = false;
            }
        } else {
            if (out != 0) {
                ok = false;
            }
        }

        outputs.push_back(out);
    }

    return ok;
}


int main(int argc, char *argv[]) {
    if (argc != 3) {
        cerr << "Usage: ./gen_queries <DPF_size> <num_DPFs>\n";
        return 1;
    }

    uint32_t size = stoi(argv[1]);
    uint32_t num = stoi(argv[2]);
    srand(time(NULL));

    for (int i = 0; i < (int)num; ++i) {
        uint64_t index = std::random_device{}() % size;
        uint64_t value = std::random_device{}() % 10000;
        auto [k0, k1] = generateDPF(index, value, size);
        vector<uint64_t> outputs;
        bool ok = EvalFull(k0, k1, size, index, value, outputs);
        if(ok) {
            cout << "Test Passed at index " << index << ": " << outputs[index] <<"!!" << endl;
        } else {
            cout << "Test Failed at index " << index << ": Expected " << value << ", Got " << outputs[index] << endl;
        }
        // cout<<"Outputs: ";
        // for(int i=0;i<(int)outputs.size();++i){
        //     cout<<outputs[i]<<" ";
        // }
        // cout<<endl;
    }

    // std::cout<<PRG(8, true).tL<<" "<<PRG(8, true).tR<<endl; 
    return 0;
}
