# Comprehensive System Architecture & DSA Design Report

**Project:** B-Tree for Disk-Oriented Search
**Course:** Data Structures and Algorithms – DASA240179E_01FIE
---

## 1. Domain Models & Property Architecture

The system is built from three main classes. Each exists to fulfil a specific requirement of the disk-oriented search problem.

### 1.1. The `Disk` Class (Simulated Disk)
- **Properties:** `blocks` (dictionary id → node), `reads`, `writes`.
- **Methods:** `new_node`, `read`, `peek`, `write`, `free`, `reset_counters`.

**Defense / Rationale:**
- **Why a separate `Disk` class?** The assignment requires a *quantitative I/O model*. If the tree accessed nodes directly, there would be no place to count block reads. By forcing every node access to go through `Disk.read`, I/O is measured accurately without changing the tree's algorithms (separation of concerns).
- **How do `read` and `peek` differ?** `read` costs one I/O. `peek` returns a node that is *already in the buffer* because it was read in a previous step (e.g. a child node read while descending and then reused by `_fix_child`). Using `read` there would count the same block twice and distort the figures. `validate()` and `inorder()` also use `peek` because they are verification tools, not part of the algorithm's cost.
- **`write`** only increments a counter, since the node has already been modified in memory; its purpose is to count how many times a block must be written back.
- **`free`** releases a block when two nodes are merged, so `blocks` reflects the blocks actually in use.

### 1.2. The `BTreeNode` Class (One Disk Block)
- **Properties:** `id`, `is_leaf`, `keys`, `children`.

**Defense / Rationale:**
- **Why does `children` store block `id`s instead of object references?** On a real disk, pointers between nodes are *block addresses*. Using ids models this faithfully and forces every descent to a child to call `Disk.read` (i.e. cost one I/O).
- **`keys` is always sorted** so the position of a key inside a node can be found with binary search (`bisect_left`).
- **Invariant `len(children) == len(keys) + 1`** for internal nodes: `k` keys split the number line into `k + 1` intervals, and each interval corresponds to exactly one child branch.
- **`is_leaf`** allows early termination in search and tells split/merge whether `children` must be handled.

### 1.3. The `BTree` Class (The Tree)
- **Properties:** `m`, `min_keys`, `disk`, `root_id`, `size`.

**Defense / Rationale:**
- **Order convention:** `m` is the maximum number of children (following Knuth, TAOCP 6.2.4), so a node holds at most `m − 1` keys.
- **Why `min_keys = ⌈m/2⌉ − 1`?** It is the minimum number of keys in a non-root node, guaranteeing every internal node has at least `⌈m/2⌉` children. Without this lower bound the tree could become "thin" and lose its low-height advantage.
- **Why store `root_id` rather than the root object?** The root changes when the tree grows (root split) or shrinks (merge up to the root), so the tree only needs to keep the address of the current root block.
- **`size`** is the actual number of keys; `validate()` uses it for cross-checking and for computing the height bounds.
- **Why `m ≥ 3`?** With `m = 2` each node holds only one key and `min_keys = 0`, so a node could be empty and the structure is no longer a proper B-Tree.

### 1.4. The `height_bounds(n, m)` Function
**Defense / Rationale:** It computes the lower and upper height bounds with **integer arithmetic** (multiplication loops) rather than floating-point `log`, avoiding rounding errors at the boundaries (for example `log_100(10^6)` must be exactly 3).

---

## 2. Core DSA Principles Applied

### 2.1. The Balance Invariant: All Leaves at the Same Level
**Mechanism:** The tree grows taller only when the **root** is split, and shrinks only when the **root** runs out of keys after a merge. Every other operation preserves the depth of all leaves.

**Defense / Rationale:** Since all leaves are at the same depth `h`, a search costs at most `h` block reads. This is what separates it from a plain BST (which can degenerate into a list, `O(n)`) and is the foundation of `O(log_m n)`.

### 2.2. Insert: Insert into a Leaf, Then Split Upwards (Bottom-Up Split)
**Algorithm:** Descend to a leaf (recording the path) and insert the key. If the node now holds `m` keys (overflow), split at `mid = m // 2`: `keys[mid]` moves up to the parent, `keys[:mid]` stays, `keys[mid+1:]` goes to a new node. If the parent overflows, repeat; if the split reaches the root, create a new root.

**Defense / Rationale:**
- **Why `mid = m // 2`?** So that both halves meet the `min_keys` minimum:

| m | Keys on overflow | Left half | Right half | `min_keys` | Valid |
|---|---|---|---|---|---|
| 3 | 3 | 1 | 1 | 1 | ✔ |
| 4 | 4 | 2 | 1 | 1 | ✔ |
| 5 | 5 | 2 | 2 | 2 | ✔ |
| 6 | 6 | 3 | 2 | 2 | ✔ |

- **Why bottom-up instead of splitting proactively on the way down?** Proactive splitting is only correct for even `m`: with odd `m` (e.g. 5), a full node has 4 keys, and removing the median leaves 3 keys that cannot be divided into two halves of at least 2 each. Bottom-up works for every `m ≥ 3`, so the test suite can run odd values of `m` too.
- **Matches the hand example (m = 4):** the sequence `10, 20, 5, 6, 12, 30, 7, 17` produces the final tree `[10 20] → [5 6 7], [12 17], [30]`, exactly as in the week-1 report.
- **Duplicate keys are rejected** (`insert` returns `False`): this keeps the in-order sequence strictly increasing and simplifies the invariants.

### 2.3. Delete: Removal, Redistribution (Borrowing) and Merge
**Algorithm:**
1. **Delete from a leaf:** remove the key from the array.
2. **Delete from an internal node:** replace the key with its **predecessor** (the largest key in the left subtree, obtained with `_pop_max`), then remove that predecessor from its leaf.
3. **While unwinding the recursion:** `_fix_child` checks the child that just lost a key; if it is under-full (`< min_keys`) then
   - **borrow from the left sibling** (if it has a spare key): the parent key moves down into the child, the sibling's last key moves up into the parent;
   - otherwise **borrow from the right sibling** (symmetric);
   - if both siblings are at the minimum, **merge** the child with one sibling together with the separating key from the parent.
4. If the root (an internal node) runs out of keys, its only child becomes the new root and the height decreases by 1.

**Defense / Rationale:**
- **Why replace with the predecessor?** The predecessor is smaller than every key in the right branch and larger than all remaining keys in the left branch, so putting it in the same position preserves the ordering, and it always lies in a leaf (so the removal reduces to the simple case).
- **Why prefer borrowing over merging?** Borrowing modifies only 3 nodes (child, sibling, parent) and does not change the number of nodes; merging can leave the parent under-full and propagate up to the root.
- **Why is a merge always valid (never exceeds `m − 1` keys)?** The under-full child has `min_keys − 1` keys, the sibling has exactly `min_keys`, plus the separator: `(min_keys − 1) + min_keys + 1 = 2·min_keys = 2(⌈m/2⌉ − 1)`, which equals `m − 2` (even m) or `m − 1` (odd m), always `≤ m − 1`.
- **Why try both the left and right sibling?** A node at the edge has only one sibling; a middle node can borrow from whichever side has a spare key and avoid an unnecessary merge.

### 2.4. Search: Binary Search Within a Node, Descend by Interval
**Algorithm:** At each node, use `bisect_left` to find position `i`; if `keys[i]` equals the target, done; if the node is a leaf, the key is absent; otherwise read `children[i]`.

**Defense / Rationale:** Searching within one node happens *in memory* (no I/O); only **descending to a child** costs one block read. Therefore the total I/O cost of a search is at most the height `h`.

### 2.5. Complexity Analysis
For `n` keys, order `m`, and `d = ⌈m/2⌉`:

- **Lower bound:** a node holds at most `m − 1` keys, so `n ≤ m^h − 1`, giving `h ≥ ⌈log_m(n+1)⌉`.
- **Upper bound:** the root has ≥ 1 key; level 2 has ≥ 2 nodes; level `k` has ≥ `2d^(k−2)` nodes; each non-root node has ≥ `d − 1` keys. Summing, `n ≥ 1 + 2(d−1)·(d^(h−1) − 1)/(d−1) = 2d^(h−1) − 1`, hence `h ≤ 1 + log_d((n+1)/2)`.
- **Search:** at most `h = O(log_m n)` block reads.
- **Insert:** `h` reads; the average number of writes is very close to 1 because splits are rare (the probability of a split decreases as `m` grows); at most about `2h + 1` writes if splits cascade to the root.
- **Delete:** similar to insert: `O(h)` I/O, with a borrow or merge at each level when needed.
- **Linear scan:** `⌈N / R⌉` reads, where `R` is the number of records per block.

---

## 3. Design Decisions

### 3.1. Separating `Disk` from `BTree` (Separation of Concerns)
- `BTree` handles only the algorithms; `Disk` handles only storage and measurement. To move to a real disk or change how I/O is counted, only `Disk` needs to be replaced; the algorithms stay untouched.
- As a result, the same tree can be used for tests (where I/O is irrelevant) and for benchmarks (where I/O matters).

### 3.2. `validate()` as a Correctness "Oracle"
`validate()` checks the tree independently of the algorithms and raises an `AssertionError` as soon as an invariant is violated:

| Invariant | Why it is checked |
|---|---|
| Keys in a node are strictly increasing | Binary search within a node is only correct if the node is sorted |
| Child keys lie in the correct interval between parent keys | Guarantees that following `children[i]` never misses a key |
| `len(children) == len(keys) + 1` | Each key interval has exactly one branch |
| Keys per node within `[min_keys, m − 1]` (root ≥ 1) | Ensures the height bounds are valid |
| All leaves at the same level | Foundation of the `O(log_m n)` bound |
| Strictly increasing in-order traversal, key count equals `size` | No lost keys, no duplicates |
| Height within `[⌈log_m(n+1)⌉, 1 + log_d((n+1)/2)]` | Cross-checks against the theory in section 2.5 |

### 3.3. Using `bisect_left` Inside a Node
Binary search inside a node reduces CPU cost (`O(log m)`) and returns exactly the child branch to descend into. I/O cost is unchanged, but large nodes (m = 128) are still searched quickly.

---

## 4. Test Strategy & Verification Flow

1. **Hand example:** the sequence `10, 20, 5, 6, 12, 30, 7, 17` (m = 4); the tree is compared level by level with the hand-traced result, then 30 is deleted and the tree `[10 17] → [5 6 7], [12], [20]` is verified (the borrowing case).
2. **Edge cases:** empty tree (search/delete/traversal), insert one element then delete it, duplicate keys, ascending/descending insertion of 1..2000 followed by random deletion down to empty (for `m = 3, 4, 5, 8`).
3. **Randomized (property-based) testing:**
   - 10,000 operations per trial (45% insert, 35% delete, 20% search), with `m ∈ {3, 4, 5, 6, 8, 16}`, two seeds and two key ranges (`300`: many merges/borrows; `3000`: taller trees).
   - Each operation's result is compared with Python's standard `set`, and `validate()` is called **after every operation**.
   - **Why use `set` as the reference model?** It is a simple, well-tested implementation; if the B-Tree and `set` disagree, the B-Tree is wrong.
4. **Benchmark with assertions:** `assert` that the height lies within the theoretical bounds and that the maximum number of block reads of a search equals the height exactly.

---

## 5. Experimental Results (Run on the Accompanying Source Code)

| m | n | Height `h` | Bounds `[low, high]` | Search (avg / max reads) | Insert (avg reads / avg writes) |
|---|---|---|---|---|---|
| 8 | 100,000 | 7 | [6, 8] | 6.78 / 7 | 6.34 / 1.42 |
| 8 | 1,000,000 | 8 | [7, 10] | 7.80 / 8 | 7.61 / 1.42 |
| 32 | 100,000 | 4 | [4, 4] | 3.96 / 4 | 3.80 / 1.09 |
| 32 | 1,000,000 | 5 | [4, 5] | 4.95 / 5 | 4.61 / 1.09 |
| 128 | 100,000 | 3 | [3, 3] | 2.99 / 3 | 2.88 / 1.02 |
| 128 | 1,000,000 | 3 | [3, 4] | 2.99 / 3 | 2.99 / 1.02 |

**Index application:** a file of 1,000,000 records, 100 records per block, `m = 129` (B = 128 keys per block): a lookup through the B-Tree costs ≈ **4 blocks** (3 tree blocks + 1 data block), while a linear scan costs ≈ **5,000 blocks** on average (10,000 in the worst case), a difference of about **1,250×**.

**Observations for the defense:**
- The measured height always lies within the theoretical bounds; the larger `m` is, the shorter the tree (h = 8, 5, 3 for m = 8, 32, 128 at n = 10⁶).
- The average number of block reads of a search is slightly below `h` because some keys are found in internal nodes (before reaching a leaf); the **maximum** number of reads equals `h` exactly.
- The number of writes per insert is close to 1 and decreases as `m` grows, because splits become increasingly rare.

---
