#include <algorithm>
#undef NDEBUG
#include <cassert>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

struct BTreeNode {
    int id;
    bool isLeaf;
    vector<int> keys;
    vector<int> values;
    vector<int> children;

    BTreeNode(int nodeId, bool leaf)
        : id(nodeId), isLeaf(leaf) {}
};

class Disk {
private:
    map<int, BTreeNode*> blocks;
    int nextId = 0;

public:
    long long reads = 0;
    long long writes = 0;

    Disk() = default;
    Disk(const Disk&) = delete;
    Disk& operator=(const Disk&) = delete;

    int newNode(bool isLeaf) {
        int id = nextId++;
        blocks[id] = new BTreeNode(id, isLeaf);
        return id;
    }

    BTreeNode* read(int id) {
        reads++;
        return blocks.at(id);
    }

    BTreeNode* peek(int id) {
        return blocks.at(id);
    }

    void write(int) {
        writes++;
    }

    void freeNode(int id) {
        auto it = blocks.find(id);
        if (it != blocks.end()) {
            delete it->second;
            blocks.erase(it);
        }
    }

    void resetCounters() {
        reads = 0;
        writes = 0;
    }

    size_t blockCount() const {
        return blocks.size();
    }

    ~Disk() {
        for (auto& entry : blocks) {
            delete entry.second;
        }
    }
};

class BTree {
private:
    int order;
    int maxKeys;
    int minKeys;
    int rootId;
    int treeSize;
    Disk disk;
    long long splitCount = 0;
    long long redistributeCount = 0;
    long long mergeCount = 0;
    long long rootGrowCount = 0;
    long long rootShrinkCount = 0;

    pair<int, int> insertRecursive(int nodeId, int key, int& value,
                                    bool& inserted) {
        BTreeNode* node = disk.read(nodeId);
        int pos = lower_bound(node->keys.begin(), node->keys.end(), key)
                  - node->keys.begin();

        if (pos < (int)node->keys.size() && node->keys[pos] == key) {
            inserted = false;
            return {0, -1};
        }

        if (node->isLeaf) {
            node->keys.insert(node->keys.begin() + pos, key);
            node->values.insert(node->values.begin() + pos, value);
        } else {
            pair<int, int> result =
                insertRecursive(node->children[pos], key, value, inserted);

            if (result.second == -1) {
                return {0, -1};
            }

            node->keys.insert(node->keys.begin() + pos, result.first);
            node->values.insert(node->values.begin() + pos, value);
            node->children.insert(node->children.begin() + pos + 1,
                                  result.second);
        }

        if ((int)node->keys.size() <= maxKeys) {
            disk.write(nodeId);
            return {0, -1};
        }

        int mid = (int)node->keys.size() / 2;
        int promotedKey = node->keys[mid];
        int rightId = disk.newNode(node->isLeaf);
        BTreeNode* right = disk.peek(rightId);

        right->keys.assign(node->keys.begin() + mid + 1, node->keys.end());

        right->values.assign(node->values.begin() + mid + 1, node->values.end());
        value = node->values[mid];

        if (!node->isLeaf) {
            right->children.assign(node->children.begin() + mid + 1,
                                   node->children.end());
            node->children.resize(mid + 1);
        }

        node->keys.resize(mid);
        node->values.resize(mid);
        disk.write(nodeId);
        disk.write(rightId);

        splitCount++;
        return {promotedKey, rightId};
    }

    pair<int, int> popMaximum(int nodeId) {
        BTreeNode* node = disk.read(nodeId);

        if (node->isLeaf) {
            pair<int, int> last = {node->keys.back(), node->values.back()};
            node->keys.pop_back();
            node->values.pop_back();
            disk.write(nodeId);
            return last;
        }

        int lastChild = (int)node->children.size() - 1;
        pair<int, int> value = popMaximum(node->children[lastChild]);
        if (fixChild(node, lastChild)) {
            disk.write(nodeId);
        }
        return value;
    }

    bool fixChild(BTreeNode* parent, int childIndex) {
        int childId = parent->children[childIndex];
        BTreeNode* child = disk.peek(childId);

        if ((int)child->keys.size() >= minKeys) {
            return false;
        }

        if (childIndex > 0) {
            int leftId = parent->children[childIndex - 1];
            BTreeNode* left = disk.read(leftId);

            if ((int)left->keys.size() > minKeys) {
                child->keys.insert(child->keys.begin(),
                                   parent->keys[childIndex - 1]);
                parent->keys[childIndex - 1] = left->keys.back();
                left->keys.pop_back();
                child->values.insert(child->values.begin(),
                                     parent->values[childIndex - 1]);
                parent->values[childIndex - 1] = left->values.back();
                left->values.pop_back();

                if (!child->isLeaf) {
                    child->children.insert(child->children.begin(),
                                           left->children.back());
                    left->children.pop_back();
                }

                disk.write(leftId);
                disk.write(childId);
                redistributeCount++;
                return true;
            }
        }

        if (childIndex + 1 < (int)parent->children.size()) {
            int rightId = parent->children[childIndex + 1];
            BTreeNode* right = disk.read(rightId);

            if ((int)right->keys.size() > minKeys) {
                child->keys.push_back(parent->keys[childIndex]);
                parent->keys[childIndex] = right->keys.front();
                right->keys.erase(right->keys.begin());
                child->values.push_back(parent->values[childIndex]);
                parent->values[childIndex] = right->values.front();
                right->values.erase(right->values.begin());

                if (!child->isLeaf) {
                    child->children.push_back(right->children.front());
                    right->children.erase(right->children.begin());
                }

                disk.write(rightId);
                disk.write(childId);
                redistributeCount++;
                return true;
            }
        }

        if (childIndex > 0) {
            int leftId = parent->children[childIndex - 1];
            BTreeNode* left = disk.peek(leftId);

            left->keys.push_back(parent->keys[childIndex - 1]);
            left->keys.insert(left->keys.end(),
                              child->keys.begin(), child->keys.end());
            left->values.push_back(parent->values[childIndex - 1]);
            left->values.insert(left->values.end(),
                                child->values.begin(), child->values.end());

            if (!child->isLeaf) {
                left->children.insert(left->children.end(),
                                      child->children.begin(),
                                      child->children.end());
            }

            parent->keys.erase(parent->keys.begin() + childIndex - 1);
            parent->values.erase(parent->values.begin() + childIndex - 1);
            parent->children.erase(parent->children.begin() + childIndex);
            disk.freeNode(childId);
            disk.write(leftId);
        } else {
            int rightId = parent->children[childIndex + 1];
            BTreeNode* right = disk.peek(rightId);

            child->keys.push_back(parent->keys[childIndex]);
            child->keys.insert(child->keys.end(),
                               right->keys.begin(), right->keys.end());
            child->values.push_back(parent->values[childIndex]);
            child->values.insert(child->values.end(),
                                 right->values.begin(), right->values.end());

            if (!child->isLeaf) {
                child->children.insert(child->children.end(),
                                       right->children.begin(),
                                       right->children.end());
            }

            parent->keys.erase(parent->keys.begin() + childIndex);
            parent->values.erase(parent->values.begin() + childIndex);
            parent->children.erase(parent->children.begin() + childIndex + 1);
            disk.freeNode(rightId);
            disk.write(childId);
        }

        mergeCount++;
        return true;
    }

    bool deleteRecursive(int nodeId, int key) {
        BTreeNode* node = disk.read(nodeId);
        int pos = lower_bound(node->keys.begin(), node->keys.end(), key)
                  - node->keys.begin();

        if (pos < (int)node->keys.size() && node->keys[pos] == key) {
            if (node->isLeaf) {
                node->keys.erase(node->keys.begin() + pos);
                node->values.erase(node->values.begin() + pos);
                disk.write(nodeId);
                return true;
            }

            pair<int, int> predecessor = popMaximum(node->children[pos]);
            node->keys[pos] = predecessor.first;
            node->values[pos] = predecessor.second;
            fixChild(node, pos);
            disk.write(nodeId);
            return true;
        }

        if (node->isLeaf) {
            return false;
        }

        int childId = node->children[pos];
        if (!deleteRecursive(childId, key)) {
            return false;
        }
        if (fixChild(node, pos)) {
            disk.write(nodeId);
        }
        return true;
    }

    long long rangeRecursive(int nodeId, int lo, int hi) {
        BTreeNode* node = disk.read(nodeId);
        int i = lower_bound(node->keys.begin(), node->keys.end(), lo)
                - node->keys.begin();
        long long count = 0;
        while (true) {
            if (!node->isLeaf) {
                count += rangeRecursive(node->children[i], lo, hi);
            }
            if (i >= (int)node->keys.size() || node->keys[i] > hi) break;
            count++;
            i++;
        }
        return count;
    }

    long long countNodes(int nodeId) const {
        BTreeNode* node = const_cast<Disk&>(disk).peek(nodeId);
        long long total = 1;
        for (int childId : node->children) {
            total += countNodes(childId);
        }
        return total;
    }

    void collectRecursive(int nodeId, bool isRoot, long long& nodes,
                          long long& keys, double& minFill) const {
        BTreeNode* node = const_cast<Disk&>(disk).peek(nodeId);
        nodes++;
        keys += (long long)node->keys.size();
        if (!isRoot) {
            minFill = min(minFill, (double)node->keys.size() / maxKeys);
        }
        for (int childId : node->children) {
            collectRecursive(childId, false, nodes, keys, minFill);
        }
    }

    string toStringRecursive(int nodeId) const {
        BTreeNode* node = const_cast<Disk&>(disk).peek(nodeId);
        string out = "[";
        for (int i = 0; i < (int)node->keys.size(); i++) {
            if (i) out += " ";
            out += to_string(node->keys[i]);
        }
        out += "]";
        if (!node->isLeaf) {
            out += "(";
            for (int childId : node->children) {
                out += toStringRecursive(childId);
            }
            out += ")";
        }
        return out;
    }

    void inorderRecursive(int nodeId, vector<int>& result) const {
        BTreeNode* node = const_cast<Disk&>(disk).peek(nodeId);

        if (node->isLeaf) {
            result.insert(result.end(), node->keys.begin(), node->keys.end());
            return;
        }

        for (int i = 0; i < (int)node->keys.size(); i++) {
            inorderRecursive(node->children[i], result);
            result.push_back(node->keys[i]);
        }
        inorderRecursive(node->children.back(), result);
    }

    void printRecursive(int nodeId, int depth) const {
        BTreeNode* node = const_cast<Disk&>(disk).peek(nodeId);
        cout << string(depth * 4, ' ') << "[";
        for (int i = 0; i < (int)node->keys.size(); i++) {
            if (i) cout << " ";
            cout << node->keys[i];
        }
        cout << "]\n";

        for (int childId : node->children) {
            printRecursive(childId, depth + 1);
        }
    }

    int validateRecursive(int nodeId, bool isRoot,
                          long long lower, long long upper,
                          vector<int>& inorderKeys,
                          set<int>& leafDepths, int depth) const {
        BTreeNode* node = const_cast<Disk&>(disk).peek(nodeId);

        assert(is_sorted(node->keys.begin(), node->keys.end()));
        assert((int)node->keys.size() <= maxKeys);
        assert(node->values.size() == node->keys.size());

        if (!isRoot) {
            assert((int)node->keys.size() >= minKeys);
        } else if (!node->isLeaf) {
            assert(!node->keys.empty());
        }

        for (int key : node->keys) {
            assert(key > lower && key < upper);
        }

        if (node->isLeaf) {
            assert(node->children.empty());
            leafDepths.insert(depth);
            inorderKeys.insert(inorderKeys.end(),
                               node->keys.begin(), node->keys.end());
            return depth;
        }

        assert(node->children.size() == node->keys.size() + 1);

        for (int i = 0; i < (int)node->keys.size(); i++) {
            long long childLower = (i == 0) ? lower : node->keys[i - 1];
            long long childUpper = node->keys[i];
            validateRecursive(node->children[i], false,
                              childLower, childUpper,
                              inorderKeys, leafDepths, depth + 1);
            inorderKeys.push_back(node->keys[i]);
        }

        long long lastLower = node->keys.empty() ? lower : node->keys.back();
        validateRecursive(node->children.back(), false,
                          lastLower, upper,
                          inorderKeys, leafDepths, depth + 1);
        return depth;
    }

public:
    explicit BTree(int m = 4) {
        if (m < 3) {
            throw invalid_argument("Order m must be at least 3.");
        }

        order = m;
        maxKeys = m - 1;
        minKeys = (m + 1) / 2 - 1;
        treeSize = 0;
        rootId = disk.newNode(true);
        disk.write(rootId);
    }

    bool search(int key) {
        int currentId = rootId;

        while (true) {
            BTreeNode* node = disk.read(currentId);
            int pos = lower_bound(node->keys.begin(), node->keys.end(), key)
                      - node->keys.begin();

            if (pos < (int)node->keys.size() && node->keys[pos] == key) {
                return true;
            }

            if (node->isLeaf) {
                return false;
            }

            currentId = node->children[pos];
        }
    }

    bool find(int key, int& value) {
        int currentId = rootId;
        while (true) {
            BTreeNode* node = disk.read(currentId);
            int pos = lower_bound(node->keys.begin(), node->keys.end(), key)
                      - node->keys.begin();
            if (pos < (int)node->keys.size() && node->keys[pos] == key) {
                value = node->values[pos];
                return true;
            }
            if (node->isLeaf) return false;
            currentId = node->children[pos];
        }
    }

    long long rangeCount(int lo, int hi) {
        return rangeRecursive(rootId, lo, hi);
    }

    bool insert(int key, int value = 0) {
        bool inserted = true;
        int carried = value;
        pair<int, int> result =
            insertRecursive(rootId, key, carried, inserted);

        if (!inserted) {
            return false;
        }

        if (result.second != -1) {
            int oldRoot = rootId;
            rootId = disk.newNode(false);
            BTreeNode* newRoot = disk.peek(rootId);
            newRoot->keys.push_back(result.first);
            newRoot->values.push_back(carried);
            newRoot->children.push_back(oldRoot);
            newRoot->children.push_back(result.second);
            disk.write(rootId);
            rootGrowCount++;
        }

        treeSize++;
        return true;
    }

    bool remove(int key) {
        if (!deleteRecursive(rootId, key)) {
            return false;
        }

        treeSize--;

        BTreeNode* root = disk.peek(rootId);
        if (!root->isLeaf && root->keys.empty()) {
            int oldRoot = rootId;
            rootId = root->children[0];
            disk.freeNode(oldRoot);
            rootShrinkCount++;
        }

        return true;
    }

    vector<int> inorder() const {
        vector<int> result;
        inorderRecursive(rootId, result);
        return result;
    }

    int height() const {
        int h = 0;
        int currentId = rootId;

        while (true) {
            h++;
            BTreeNode* node = const_cast<Disk&>(disk).peek(currentId);
            if (node->isLeaf) return h;
            currentId = node->children[0];
        }
    }

    void printTree() const {
        printRecursive(rootId, 0);
    }

    bool validate() const {
        vector<int> keys;
        set<int> leafDepths;

        validateRecursive(rootId, true, -((long long)1 << 60),
                          ((long long)1 << 60), keys, leafDepths, 0);

        assert(leafDepths.size() == 1);
        assert(is_sorted(keys.begin(), keys.end()));
        assert((int)keys.size() == treeSize);
        assert(set<int>(keys.begin(), keys.end()).size() == keys.size());
        assert(countNodes(rootId) == (long long)disk.blockCount());

        if (treeSize > 0) {
            long long h = height();
            assert(h >= heightLower(treeSize, order));
            assert(h <= heightUpper(treeSize, (order + 1) / 2));
        }
        return true;
    }

    static long long heightLower(long long n, int m) {
        long long h = 0;
        unsigned long long p = 1;
        while (p < (unsigned long long)(n + 1)) {
            p *= m;
            h++;
        }
        return h;
    }

    static long long heightUpper(long long n, int d) {
        if (n == 0) return 1;
        long long h = 1;
        unsigned long long p = 1;
        while (2ULL * p * d <= (unsigned long long)(n + 1)) {
            p *= d;
            h++;
        }
        return h;
    }

    struct TreeStats {
        long long nodes = 0;
        long long keys = 0;
        double minFill = 1.0;
    };

    TreeStats collectStats() const {
        TreeStats stats;
        collectRecursive(rootId, true, stats.nodes, stats.keys, stats.minFill);
        return stats;
    }

    string toString() const {
        return toStringRecursive(rootId);
    }

    int size() const { return treeSize; }
    int getOrder() const { return order; }
    int getMaxKeys() const { return maxKeys; }
    int getMinKeys() const { return minKeys; }
    long long getBlockCount() const { return (long long)disk.blockCount(); }
    long long getSplits() const { return splitCount; }
    long long getRedistributions() const { return redistributeCount; }
    long long getMerges() const { return mergeCount; }
    long long getRootGrows() const { return rootGrowCount; }
    long long getRootShrinks() const { return rootShrinkCount; }

    long long getReads() const { return disk.reads; }
    long long getWrites() const { return disk.writes; }
    void resetIO() { disk.resetCounters(); }
};

#ifndef BTREE_NO_MAIN
int main() {
    BTree tree(4);
    vector<int> values = {10, 20, 5, 6, 12, 30, 7, 17};

    cout << "=== B-TREE ORDER 4 ===\n";
    cout << "Insert: ";
    for (int value : values) {
        cout << value << " ";
        tree.insert(value);
        tree.validate();
    }

    cout << "\n\nTree after insertion:\n";
    tree.printTree();

    cout << "\nIn-order: ";
    for (int key : tree.inorder()) cout << key << " ";
    cout << "\nHeight: " << tree.height() << "\n";

    cout << "\nSearch 17: " << (tree.search(17) ? "Found" : "Not found");
    cout << "\nSearch 99: " << (tree.search(99) ? "Found" : "Not found");

    cout << "\n\nDelete 30:\n";
    tree.remove(30);
    tree.validate();
    tree.printTree();

    cout << "\nIn-order after deletion: ";
    for (int key : tree.inorder()) cout << key << " ";
    cout << "\nHeight after deletion: " << tree.height() << "\n";

    cout << "\nDisk reads: " << tree.getReads();
    cout << "\nDisk writes: " << tree.getWrites() << "\n";

    cout << "\nAll checks passed.\n";
    return 0;
}
#endif
