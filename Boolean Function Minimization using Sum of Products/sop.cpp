// sop.cpp
// Espresso?style SOP minimizer (只實作 expand + irredundant_cover)
// C++17

#include <bits/stdc++.h>
using namespace std;

using u32 = uint32_t;

// Implicant: mask bit = 1 表示 “–”，0 表示固定；value 存固定位值
struct Implicant {
    u32 mask;
    u32 value;
    bool operator==(Implicant const &o) const {
        return mask == o.mask && value == o.value;
    }
};
struct ImpHash {
    size_t operator()(Implicant const &imp) const noexcept {
        return ((size_t)imp.mask << 32) ^ imp.value;
    }
};

// Binary trie for on/off?set 快速查詢
struct BitTrie {
    struct Node {
        Node* c[2] = {nullptr, nullptr};
        vector<u32> leaves;
    };
    Node* root = new Node();
    int n;
    BitTrie(int bits) : n(bits) {}

    void insert(u32 m) {
        Node* p = root;
        for (int i = n - 1; i >= 0; --i) {
            int b = (m >> i) & 1;
            if (!p->c[b]) p->c[b] = new Node();
            p = p->c[b];
        }
        p->leaves.push_back(m);
    }

    bool hasConflict(Implicant const &imp) const {
        return dfsConflict(root, n - 1, imp);
    }

    void collectOnset(Implicant const &imp, vector<u32> &out) const {
        dfsCollect(root, n - 1, imp, out);
    }

  private:
    bool dfsConflict(Node* p, int bit, Implicant const &imp) const {
        if (!p) return false;
        if (bit < 0) {
            return !p->leaves.empty();
        }
        if ((imp.mask >> bit) & 1) {
            return dfsConflict(p->c[0], bit - 1, imp)
                || dfsConflict(p->c[1], bit - 1, imp);
        } else {
            int b = (imp.value >> bit) & 1;
            return dfsConflict(p->c[b], bit - 1, imp);
        }
    }

    void dfsCollect(Node* p, int bit,
                    Implicant const &imp, vector<u32> &out) const {
        if (!p) return;
        if (bit < 0) {
            for (u32 m : p->leaves) out.push_back(m);
            return;
        }
        if ((imp.mask >> bit) & 1) {
            dfsCollect(p->c[0], bit - 1, imp, out);
            dfsCollect(p->c[1], bit - 1, imp, out);
        } else {
            int b = (imp.value >> bit) & 1;
            dfsCollect(p->c[b], bit - 1, imp, out);
        }
    }
};

// EXPAND：對每個初始 implicant 做 BFS，盡量 turn-off 固定位成 don't-care
vector<Implicant> expand(vector<Implicant> const &F,
                         BitTrie const &off_trie,
                         int n) {
    unordered_set<Implicant, ImpHash> primes;
    for (auto const &orig : F) {
        queue<Implicant> q;
        q.push(orig);
        while (!q.empty()) {
            Implicant imp = q.front(); q.pop();
            bool grew = false;
            for (int i = 0; i < n; ++i) {
                if (!((imp.mask >> i) & 1)) {
                    Implicant cand = imp;
                    cand.mask |= (1u << i);
                    if (!off_trie.hasConflict(cand)) {
                        grew = true;
                        q.push(cand);
                    }
                }
            }
            if (!grew) primes.insert(imp);
        }
    }
    vector<Implicant> out;
    out.reserve(primes.size());
    for (auto const &imp : primes) out.push_back(imp);
    return out;
}

// Simplified “one-pass” expand: for each implicant, greedily turn 
// fixed bits into don’t-cares in index order.
vector<Implicant> expand_simplified(
    const vector<Implicant> &F,
    const BitTrie           &off_trie,
    int                       n)
{
    vector<Implicant> out;
    out.reserve(F.size());

    // 對每個初始 implicant 做一次「掃一輪 bit」擴展
    for (Implicant imp : F) {
        // 嘗試把每個固定 bit 放寬成 don’t-care
        for (int i = 0; i < n; ++i) {
            // 如果該位已是 don’t-care (mask bit=1)，跳過
            if ((imp.mask >> i) & 1) 
                continue;

            // 臨時放寬第 i 位
            u32 oldMask = imp.mask;
            imp.mask |= (1u << i);

            // 衝突檢查：若衝突，就還原；否則保留這次放寬
            if (off_trie.hasConflict(imp)) {
                imp.mask = oldMask;
            }
        }

        // 一輪 sweep 完成後，所得 implicant 視為 prime
        out.push_back(imp);
    }
    
    


    return out;
}


// IRREDUNDANT_COVER：去除非必須 implicant，維持覆蓋所有 on-set
vector<Implicant> irredundant_cover(vector<Implicant> const &F,
                                    BitTrie const &on_trie,
                                    int n) {
    int m = F.size();
    unordered_map<u32,int> cover_count;
    vector<vector<u32>> cover_list(m);

    for (int i = 0; i < m; ++i) {
        on_trie.collectOnset(F[i], cover_list[i]);
        for (u32 mt : cover_list[i]) {
            cover_count[mt]++;
        }
    }

    vector<Implicant> result;
    result.reserve(m);
    for (int i = 0; i < m; ++i) {
        bool needed = false;
        for (u32 mt : cover_list[i]) {
            if (cover_count[mt] == 1) {
                needed = true;
                break;
            }
        }
        if (needed) {
            result.push_back(F[i]);
        } else {
            for (u32 mt : cover_list[i]) {
                cover_count[mt]--;
            }
        }
    }
    return result;
}

// 保留原來 out 裡的先後次序、只去重不排序
vector<Implicant> stable_dedup(const vector<Implicant> &out) {
    vector<Implicant> result;
    result.reserve(out.size());

    unordered_set<Implicant, ImpHash> seen;
    seen.reserve(out.size());

    for (auto const &imp : out) {
        // insert 第二個回傳值 .second == true 表示這是第一次 insert
        if (seen.insert(imp).second) {
            result.push_back(imp);
        }
    }
    return result;
}



int main(int argc, char** argv) {
    if (argc != 3) {
        cerr << "Usage: ./sop <input.txt> <output.sop>\n";
        return 1;
    }
    ifstream fin(argv[1]);
    if (!fin) {
        cerr << "Error: cannot open input file\n";
        return 2;
    }
    ofstream fout(argv[2]);
    if (!fout) {
        cerr << "Error: cannot open output file\n";
        return 3;
    }

    int n;
    fin >> n;
    string line;
    getline(fin, line); // skip to end of first line

    vector<u32> on_list, dc_list;
    // on_set
    getline(fin, line);
    {
        istringstream iss(line);
        u32 m;
        while (iss >> m) on_list.push_back(m);
    }
    // dc_set
    getline(fin, line);
    {
        istringstream iss(line);
        u32 m;
        while (iss >> m) dc_list.push_back(m);
    }

    u32 N = (n < 31 ? (1u << n) : 0);
    vector<char> mark(N, 0);
    for (u32 m : on_list) mark[m] = 1;
    for (u32 m : dc_list) mark[m] = 2;

    BitTrie off_trie(n), on_trie(n);
    for (u32 m : on_list) on_trie.insert(m);
    for (u32 m = 0; m < N; ++m) {
        if (mark[m] == 0) off_trie.insert(m);
    }

    // 初始 cover：每個 on-set minterm 自成一 implicant
    vector<Implicant> F0;
    F0.reserve(on_list.size());
    for (u32 m : on_list) {
        F0.push_back({0u, m});
    }
    
    // 在 main() 讀完 on_list, dc_list, 並 build off_trie 之後：
uint32_t offSimpleMask = 0;
for (uint32_t m = 0; m < (1u<<n); ++m) {
    if (mark[m] == 0)  // off-set
        offSimpleMask |= m;
}


    vector<Implicant> F1, F2, clean;

    if(n>20) {
    F1 = expand_simplified(F0, off_trie, n);
    // 在 expand_simplified() 或其他返回 out 之后，?用：
    clean = stable_dedup(F1);
    F2 = irredundant_cover(clean, on_trie, n);

    //F2 = irredundant_cover(F1, on_trie, n);
    }
    else {
    F1 = expand(F0, off_trie, n);
    
    F2 = irredundant_cover(F1, on_trie, n);
   
    } 

    // 輸出結果到檔案
    if(n!=0) {
        for (auto const &imp : F2) {
            string s;
            s.reserve(n);
            for (int i = n - 1; i >= 0; --i) {
                if ((imp.mask >> i) & 1)        s.push_back('-');
                else if ((imp.value >> i) & 1)  s.push_back('1');
                else                             s.push_back('0');
            }
            fout << s << "\n";
        }
    }

    return 0;
}
