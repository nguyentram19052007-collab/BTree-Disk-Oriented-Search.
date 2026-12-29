#include <algorithm>
#include <stdexcept>
#include <vector>

struct BPlusNode {
    bool isLeaf;
    std::vector<int> keys;
    std::vector<int> values;
    std::vector<int> children;
    int next = -1;
};

class BPlusTree {
    std::vector<BPlusNode> blocks;
    int order, maxKeys, rootId = 0, count = 0;

    int newNode(bool leaf) {
        blocks.push_back(BPlusNode{leaf, {}, {}, {}, -1});
        return (int)blocks.size() - 1;
    }
    static int upper(const std::vector<int>& v, int k) {
        return std::upper_bound(v.begin(), v.end(), k) - v.begin();
    }
    std::pair<int, int> insertRec(int id, int key, int value, bool& ok) {
        reads++;
        if (blocks[id].isLeaf) {
            BPlusNode& n = blocks[id];
            int pos = std::lower_bound(n.keys.begin(), n.keys.end(), key) - n.keys.begin();
            if (pos < (int)n.keys.size() && n.keys[pos] == key) { ok = false; return {0, -1}; }
            n.keys.insert(n.keys.begin() + pos, key);
            n.values.insert(n.values.begin() + pos, value);
        } else {
            int pos = upper(blocks[id].keys, key);
            auto up = insertRec(blocks[id].children[pos], key, value, ok);
            if (up.second == -1) return {0, -1};
            BPlusNode& n = blocks[id];
            n.keys.insert(n.keys.begin() + pos, up.first);
            n.children.insert(n.children.begin() + pos + 1, up.second);
        }
        if ((int)blocks[id].keys.size() <= maxKeys) return {0, -1};

        int rightId = newNode(blocks[id].isLeaf);
        BPlusNode& n = blocks[id];
        BPlusNode& r = blocks[rightId];
        int mid = (int)n.keys.size() / 2, sep = n.keys[mid];
        if (n.isLeaf) {
            r.keys.assign(n.keys.begin() + mid, n.keys.end());
            r.values.assign(n.values.begin() + mid, n.values.end());
            n.values.resize(mid);
            r.next = n.next;
            n.next = rightId;
        } else {
            r.keys.assign(n.keys.begin() + mid + 1, n.keys.end());
            r.children.assign(n.children.begin() + mid + 1, n.children.end());
            n.children.resize(mid + 1);
        }
        n.keys.resize(mid);
        return {sep, rightId};
    }
    int findLeaf(int key) {
        int id = rootId;
        reads++;
        while (!blocks[id].isLeaf) {
            id = blocks[id].children[upper(blocks[id].keys, key)];
            reads++;
        }
        return id;
    }

public:
    long long reads = 0;

    explicit BPlusTree(int m) : order(m), maxKeys(m - 1) {
        if (m < 3) throw std::invalid_argument("Order m must be at least 3.");
        rootId = newNode(true);
    }
    bool insert(int key, int value = 0) {
        bool ok = true;
        auto up = insertRec(rootId, key, value, ok);
        if (up.second != -1) {
            int old = rootId;
            rootId = newNode(false);
            blocks[rootId].keys = {up.first};
            blocks[rootId].children = {old, up.second};
        }
        if (ok) count++;
        return ok;
    }
    bool find(int key, int& value) {
        const BPlusNode& n = blocks[findLeaf(key)];
        int pos = std::lower_bound(n.keys.begin(), n.keys.end(), key) - n.keys.begin();
        if (pos == (int)n.keys.size() || n.keys[pos] != key) return false;
        value = n.values[pos];
        return true;
    }
    long long rangeCount(int lo, int hi) {
        int id = findLeaf(lo);
        long long c = 0;
        while (true) {
            for (int k : blocks[id].keys) {
                if (k > hi) return c;
                if (k >= lo) c++;
            }
            id = blocks[id].next;
            if (id == -1) return c;
            reads++;
        }
    }
    int height() const {
        int h = 1;
        for (int id = rootId; !blocks[id].isLeaf; id = blocks[id].children[0]) h++;
        return h;
    }
    int size() const { return count; }
    size_t blockCount() const { return blocks.size(); }
    std::vector<int> leafKeys() const {
        int id = rootId;
        while (!blocks[id].isLeaf) id = blocks[id].children[0];
        std::vector<int> out;
        for (; id != -1; id = blocks[id].next)
            out.insert(out.end(), blocks[id].keys.begin(), blocks[id].keys.end());
        return out;
    }
};
