#define BTREE_NO_MAIN
#include "btree.cpp"
#include "bplus.cpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <numeric>
#include <random>

struct Record { int key; char payload[36]; };
const int N = 1000000, R = 100;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d\n", __LINE__); exit(1); } } while (0)

long long linearScan(FILE* f, int key, bool& found) {
    Record buf[R];
    long long blocks = 0;
    size_t got;
    found = false;
    rewind(f);
    while ((got = fread(buf, sizeof(Record), R, f)) > 0) {
        blocks++;
        for (size_t i = 0; i < got; i++)
            if (buf[i].key == key) { found = true; return blocks; }
    }
    return blocks;
}

void testBPlus() {
    for (int m : {3, 4, 5, 8, 33}) {
        BPlusTree t(m);
        map<int, int> ref;
        mt19937 rng(m);
        for (int op = 0; op < 20000; op++) {
            int k = rng() % 5000;
            CHECK(t.insert(k, op) == ref.insert({k, op}).second);
            int q = rng() % 5000, v = -1;
            bool a = t.find(q, v);
            CHECK(a == (ref.count(q) > 0));
            if (a) CHECK(v == ref[q]);
            if (op % 500 == 0) {
                vector<int> e;
                for (auto& p : ref) e.push_back(p.first);
                CHECK(t.leafKeys() == e);
                CHECK(t.rangeCount(q, q + 300) ==
                      distance(ref.lower_bound(q), ref.upper_bound(q + 300)));
            }
        }
    }
    printf("B+ prototype: 5 orders x 20000 inserts, 0 mismatches\n");
}

void testValues() {
    for (int m : {3, 4, 5, 8, 33}) {
        BTree t(m);
        map<int, int> ref;
        mt19937 rng(100 + m);
        for (int op = 0; op < 20000; op++) {
            int k = rng() % 1500;
            if (rng() % 100 < ((op / 2500) % 2 ? 30u : 70u))
                CHECK(t.insert(k, op) == ref.insert({k, op}).second);
            else
                CHECK(t.remove(k) == (ref.erase(k) > 0));
            t.validate();
            int q = rng() % 1500, v = -1;
            bool a = t.find(q, v);
            CHECK(a == (ref.count(q) > 0));
            if (a) CHECK(v == ref[q]);
            if (op % 500 == 0)
                CHECK(t.rangeCount(q, q + 100) ==
                      distance(ref.lower_bound(q), ref.upper_bound(q + 100)));
        }
    }
    printf("B-Tree key->RID: 5 orders x 20000 ops, 0 mismatches\n");
}

int main() {
    testValues();
    testBPlus();

    vector<int> perm(N);
    iota(perm.begin(), perm.end(), 0);
    mt19937 rng(2026);
    shuffle(perm.begin(), perm.end(), rng);
    {
        ofstream out("records.bin", ios::binary);
        for (int i = 0; i < N; i++) {
            Record r;
            r.key = 2 * perm[i];
            memset(r.payload, 'a' + i % 26, sizeof r.payload);
            out.write((const char*)&r, sizeof r);
        }
    }
    FILE* f = fopen("records.bin", "rb");
    CHECK(f);

    const int QS = 1000;
    long long hitSum = 0, missSum = 0;
    bool found;
    for (int q = 0; q < QS; q++) {
        hitSum += linearScan(f, 2 * (int)(rng() % N), found);
        CHECK(found);
    }
    for (int q = 0; q < 50; q++) {
        missSum += linearScan(f, 2 * (int)(rng() % N) + 1, found);
        CHECK(!found);
    }
    double scanHit = (double)hitSum / QS, scanMiss = (double)missSum / 50;
    printf("linear scan: hit %.1f, miss %.1f blocks\n", scanHit, scanMiss);

    ofstream csv("index_results.csv");
    csv << "structure,m,height,index_blocks,build_reads,hit_reads,miss_reads,scan_hit,scan_miss,speedup_hit\n";
    ofstream rc("range_results.csv");
    rc << "m,range_keys,btree_reads,bplus_reads\n";

    for (int m : {8, 32, 129}) {
        BTree bt(m);
        BPlusTree bp(m);
        rewind(f);
        Record buf[R];
        int rid = 0;
        size_t got;
        while ((got = fread(buf, sizeof(Record), R, f)) > 0)
            for (size_t i = 0; i < got; i++, rid++) {
                CHECK(bt.insert(buf[i].key, rid));
                CHECK(bp.insert(buf[i].key, rid));
            }
        CHECK(rid == N);
        bt.validate();
        long long buildB = bt.getReads(), buildP = bp.reads;

        const int Q = 10000;
        for (int s = 0; s < 2; s++) {
            mt19937 g(7);
            long long hit = 0, miss = 0;
            for (int q = 0; q < Q; q++) {
                int key = 2 * (int)(g() % N), v = -1;
                long long before = s ? bp.reads : bt.getReads();
                CHECK(s ? bp.find(key, v) : bt.find(key, v));
                hit += (s ? bp.reads : bt.getReads()) - before;
                Record r;
                fseek(f, (long)(v / R) * R * sizeof(Record) + (v % R) * sizeof(Record), SEEK_SET);
                CHECK(fread(&r, sizeof r, 1, f) == 1 && r.key == key);
                hit += 1;
                before = s ? bp.reads : bt.getReads();
                CHECK(!(s ? bp.find(key + 1, v) : bt.find(key + 1, v)));
                miss += (s ? bp.reads : bt.getReads()) - before;
            }
            double h = (double)hit / Q, ms = (double)miss / Q;
            int ht = s ? bp.height() : bt.height();
            long long blocks = s ? (long long)bp.blockCount() : bt.getBlockCount();
            const char* name = s ? "B+Tree" : "BTree";
            printf("%-7s m=%3d h=%d blocks=%lld hit=%.3f miss=%.3f x%.0f\n",
                   name, m, ht, blocks, h, ms, scanHit / h);
            csv << name << ',' << m << ',' << ht << ',' << blocks << ',' << (s ? buildP : buildB) << ','
                << h << ',' << ms << ',' << scanHit << ',' << scanMiss << ',' << scanHit / h << '\n';
        }

        for (int len : {100, 1000, 10000, 100000}) {
            mt19937 g(11);
            long long a = 0, b = 0;
            for (int q = 0; q < 100; q++) {
                int lo = 2 * (int)(g() % (N - len)), hi = lo + 2 * (len - 1);
                long long x = bt.getReads(), y = bp.reads;
                CHECK(bt.rangeCount(lo, hi) == len);
                CHECK(bp.rangeCount(lo, hi) == len);
                a += bt.getReads() - x;
                b += bp.reads - y;
            }
            printf("  range %6d: btree %.1f  b+ %.1f\n", len, a / 100.0, b / 100.0);
            rc << m << ',' << len << ',' << a / 100.0 << ',' << b / 100.0 << '\n';
        }
    }
    fclose(f);
    return 0;
}
