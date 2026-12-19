#define BTREE_NO_MAIN
#include "btree.cpp"

#include <fstream>
#include <numeric>
#include <random>
#include <cstdio>
#include <cstdlib>

static long long g_checks = 0;

#define CHECK(cond, msg) do { g_checks++; if (!(cond)) { \
    printf("  [FAIL] %s  (line %d)\n", msg, __LINE__); exit(1); } } while (0)

#define VALID(t) do { (t).validate(); g_checks++; } while (0)

static void edgeTests() {
    printf("=== EDGE-CASE TESTS ===\n");

    {
        BTree t(4);
        for (int k : {10, 20, 5, 6, 12, 30, 7, 17}) { t.insert(k); VALID(t); }
        printf("[E1] after inserts : %s\n", t.toString().c_str());
        CHECK(t.toString() == "[10 20]([5 6 7][12 17][30])", "hand-trace insert result");
        CHECK(t.search(17) && !t.search(99), "Search(17)=Found, Search(99)=Not Found");

        CHECK(t.remove(30), "Delete(30)");
        CHECK(t.getRedistributions() == 1 && t.getMerges() == 0, "Delete(30) uses redistribution only");
        printf("     after Delete(30): %s  (redistributions=%lld)\n", t.toString().c_str(), t.getRedistributions());
        CHECK(t.toString() == "[10 17]([5 6 7][12][20])", "hand-trace delete result");
        VALID(t);
        CHECK(t.inorder() == vector<int>({5, 6, 7, 10, 12, 17, 20}), "in-order 5 6 7 10 12 17 20");

        CHECK(t.remove(20), "Delete(20)");
        CHECK(t.getMerges() == 1, "Delete(20) forces a merge");
        printf("     after Delete(20): %s  (merges=%lld)\n", t.toString().c_str(), t.getMerges());
        CHECK(t.toString() == "[10]([5 6 7][12 17])", "hand-trace merge result");
        VALID(t);

        CHECK(t.remove(10), "Delete(10)");
        printf("     after Delete(10): %s\n", t.toString().c_str());
        CHECK(t.toString() == "[7]([5 6][12 17])", "internal-node delete uses predecessor");
        VALID(t);
    }

    {
        BTree t(5);
        CHECK(!t.search(1) && !t.remove(1), "empty tree: search/remove return false");
        CHECK(t.inorder().empty() && t.size() == 0 && t.height() == 1, "empty tree: in-order, size, height");
        VALID(t);
        printf("[E2] empty tree                         OK\n");
    }

    {
        BTree t(4);
        CHECK(t.insert(42) && t.search(42) && t.size() == 1, "single insert");
        CHECK(!t.insert(42) && t.size() == 1, "duplicate rejected");
        VALID(t);
        CHECK(t.remove(42) && t.size() == 0 && t.inorder().empty(), "delete the only key");
        VALID(t);
        CHECK(t.insert(7) && t.search(7), "tree reusable after becoming empty");
        VALID(t);
        printf("[E3] single element                     OK\n");
    }

    {
        BTree t(4);
        for (int k = 1; k <= 20; k++) t.insert(k);
        string before = t.toString();
        CHECK(!t.remove(999) && !t.remove(0), "remove of absent key returns false");
        CHECK(t.toString() == before, "tree unchanged after removing absent key");
        CHECK(!t.search(0) && !t.search(21), "search of absent key returns false");
        VALID(t);
        printf("[E4] absent key (search/remove)         OK\n");
    }

    {
        BTree t(6);
        int accepted = 0;
        for (int i = 0; i < 1000; i++) accepted += t.insert(5) ? 1 : 0;
        CHECK(accepted == 1 && t.size() == 1 && t.height() == 1, "1000 x insert(5) keeps exactly one key");
        VALID(t);
        printf("[E5] all-duplicate input                OK\n");
    }

    for (int m : {3, 4, 5, 6, 7, 10, 16}) {
        const int N = 800;
        for (int mode = 0; mode < 3; mode++) {
            vector<int> ks(N);
            for (int i = 0; i < N; i++) ks[i] = (mode == 0) ? i : (mode == 1) ? N - i : (i % 2 ? N - i : i);

            for (int order = 0; order < 3; order++) {
                BTree t(m);
                for (int k : ks) { CHECK(t.insert(k), "adversarial insert"); VALID(t); }
                CHECK(t.size() == N, "adversarial size");

                vector<int> del = t.inorder();
                if (order == 1) reverse(del.begin(), del.end());
                if (order == 2) {
                    vector<int> v;
                    int lo = N / 2, hi = N / 2 + 1;
                    while (lo >= 0 || hi < N) {
                        if (lo >= 0) v.push_back(del[lo--]);
                        if (hi < N) v.push_back(del[hi++]);
                    }
                    del = v;
                }

                int prevH = t.height();
                for (int k : del) {
                    CHECK(t.remove(k), "adversarial remove");
                    VALID(t);
                    CHECK(t.height() <= prevH, "height never grows on remove");
                    prevH = t.height();
                }
                CHECK(t.size() == 0 && t.inorder().empty(), "empty after deleting everything");
            }
        }
    }
    printf("[E6] adversarial asc/desc/zig-zag x delete asc/desc/middle-out, m in {3,4,5,6,7,10,16}  OK\n");

    {
        BTree t(4);
        for (int k = 1; k <= 40; k++) t.insert(k);
        int h = t.height();
        long long grows = t.getRootGrows();
        for (int k = 1; k <= 40; k++) { t.remove(k); VALID(t); }
        printf("[E7] height reached %d (root grew %lld times); root shrank %lld times  OK\n", h, grows, t.getRootShrinks());
        CHECK(t.getRootShrinks() == h - 1, "root shrank h-1 times");
    }

    printf("Edge tests passed (%lld checks).\n\n", g_checks);
}

static void randomTests() {
    printf("=== RANDOMIZED TESTS (oracle = std::set, validate() after EVERY operation) ===\n");
    printf("%4s %6s %8s %7s %7s %8s %8s %8s %7s %9s\n",
           "m", "seed", "ops", "ins", "del", "splits", "redist", "merges", "maxH", "minFill");

    const int OPS = 20000, RANGE = 1500;
    long long totalOps = 0;

    for (int m : {3, 4, 5, 6, 8, 16, 33}) {
        for (int seed = 1; seed <= 2; seed++) {
            BTree t(m);
            set<int> ref;
            mt19937 rng(1000 * m + seed);
            long long ni = 0, nd = 0;
            int maxH = 0;
            double minFill = 1.0;

            for (int op = 0; op < OPS; op++) {
                double pIns = ((op / 2500) % 2 == 0) ? 0.75 : 0.25;
                int k = rng() % RANGE;
                double r = (rng() % 1000) / 1000.0;

                if (r < 0.15) {
                    CHECK(t.search(k) == (ref.count(k) > 0), "search matches oracle");
                } else if (r < 0.15 + 0.85 * pIns) {
                    bool a = t.insert(k), b = ref.insert(k).second;
                    CHECK(a == b, "insert result matches oracle");
                    ni += a;
                } else {
                    bool a = t.remove(k), b = ref.erase(k) > 0;
                    CHECK(a == b, "remove result matches oracle");
                    nd += a;
                }

                t.validate();
                g_checks++;
                CHECK(t.size() == (int)ref.size(), "size matches oracle");
                maxH = max(maxH, t.height());

                BTree::TreeStats s = t.collectStats();
                if (s.nodes > 1) minFill = min(minFill, s.minFill);

                if (op % 500 == 0) {
                    CHECK(t.inorder() == vector<int>(ref.begin(), ref.end()), "in-order matches sorted oracle");
                }
            }
            CHECK(t.inorder() == vector<int>(ref.begin(), ref.end()), "final in-order matches oracle");
            printf("%4d %6d %8d %7lld %7lld %8lld %8lld %8lld %7d %9.3f\n",
                   m, seed, OPS, ni, nd, t.getSplits(), t.getRedistributions(), t.getMerges(), maxH, minFill);
            totalOps += OPS;
        }
    }
    printf("PASSED: %lld operations, %lld checks, 0 violations.\n\n", totalOps, g_checks);
}

static void ioExperiment() {
    printf("=== I/O MODEL: block reads vs (m, n); one node = one disk block of B = m-1 keys ===\n");
    ofstream csv("io_results.csv");
    csv << "mode,m,B,n,height,h_lower,h_upper,avg_search_reads_hit,avg_search_reads_miss,"
           "avg_insert_reads,avg_insert_writes,fill_ratio,blocks,max_search_reads_hit,"
           "avg_insert_reads_cum,avg_insert_writes_cum\n";
    printf("%-10s %4s %8s %3s %5s %5s | %8s %8s %4s | %8s %8s | %6s\n",
           "mode", "m", "n", "h", "hmin", "hmax", "srch_hit", "srch_mis", "max", "ins_rd", "ins_wr", "fill");

    const vector<int> Ms = {4, 8, 16, 32, 64, 128, 256};
    const vector<int> Ns = {100000, 250000, 500000, 750000, 1000000};
    const int Q = 20000;
    const int N = Ns.back();

    for (string mode : {"random", "sequential"}) {
        for (int m : Ms) {
            if (mode == "sequential" && m != 16 && m != 64) continue;

            BTree t(m);
            vector<int> perm(N);
            iota(perm.begin(), perm.end(), 0);
            mt19937 rng(12345);
            if (mode == "random") shuffle(perm.begin(), perm.end(), rng);

            int next = 0;
            long long cumR = 0, cumW = 0;

            for (int n : Ns) {
                if (mode == "sequential" && n != 100000 && n != 1000000) {
                    t.resetIO();
                    while (next < n) t.insert(2 * perm[next++]);
                    cumR += t.getReads();
                    cumW += t.getWrites();
                    continue;
                }

                int cnt = n - next;
                t.resetIO();
                while (next < n) t.insert(2 * perm[next++]);
                long long dr = t.getReads(), dw = t.getWrites();
                cumR += dr;
                cumW += dw;
                double insR = (double)dr / cnt, insW = (double)dw / cnt;
                double cumInsR = (double)cumR / n, cumInsW = (double)cumW / n;

                uniform_int_distribution<int> pick(0, n - 1), pickAbs(0, N - 1);

                long long hitTotal = 0, hitMax = 0;
                for (int q = 0; q < Q; q++) {
                    t.resetIO();
                    if (!t.search(2 * perm[pick(rng)])) { printf("BUG: key missing\n"); exit(1); }
                    hitTotal += t.getReads();
                    hitMax = max(hitMax, t.getReads());
                }
                double sh = (double)hitTotal / Q;

                long long missTotal = 0;
                for (int q = 0; q < Q; q++) {
                    t.resetIO();
                    if (t.search(2 * pickAbs(rng) + 1)) { printf("BUG: phantom key\n"); exit(1); }
                    missTotal += t.getReads();
                }
                double sm = (double)missTotal / Q;

                t.validate();
                BTree::TreeStats s = t.collectStats();
                double fill = (double)s.keys / ((double)s.nodes * t.getMaxKeys());
                int h = t.height();
                long long hLo = BTree::heightLower(n, m), hHi = BTree::heightUpper(n, (m + 1) / 2);

                printf("%-10s %4d %8d %3d %5lld %5lld | %8.3f %8.3f %4lld | %8.3f %8.3f | %6.3f\n",
                       mode.c_str(), m, n, h, hLo, hHi, sh, sm, hitMax, insR, insW, fill);
                csv << mode << ',' << m << ',' << (m - 1) << ',' << n << ',' << h << ','
                    << hLo << ',' << hHi << ',' << sh << ',' << sm << ',' << insR << ',' << insW << ','
                    << fill << ',' << s.nodes << ',' << hitMax << ',' << cumInsR << ',' << cumInsW << '\n';
            }
        }
    }
    printf("Wrote io_results.csv\n\n");
}

int main(int argc, char** argv) {
    string mode = argc > 1 ? argv[1] : "all";
    if (mode == "edge" || mode == "all") edgeTests();
    if (mode == "random" || mode == "all") randomTests();
    if (mode == "io" || mode == "all") ioExperiment();
    return 0;
}
