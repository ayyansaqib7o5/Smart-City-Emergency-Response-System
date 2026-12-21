#pragma once
// =============================================================================
//  AVLTree<K, V> - custom self-balancing binary search tree
//
//  Used in the application for:
//    * The master store of response vehicles keyed by vehicle ID
//      (VehicleManager). Values are std::shared_ptr<ResponseVehicle>, so the
//      tree owns polymorphic Ambulance / FireTruck / PoliceVehicle objects.
//      Inorder traversal gives vehicles in ID order for listings.
//
//  Invariant: for every node |height(left) - height(right)| <= 1.
//  After every insert/delete the path back to the root is rebalanced with the
//  four classic cases:  LL -> right rotation, RR -> left rotation,
//                       LR -> left(child) + right, RL -> right(child) + left.
//
//  Complexity: insert / remove / search O(log n), traversal O(n).
// =============================================================================
#include <algorithm>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace dsa {

template <typename K, typename V>
class AVLTree {
    struct Node {
        K key;
        V value;
        int height = 1;  // leaf height = 1
        std::unique_ptr<Node> left, right;
        Node(K k, V v) : key(std::move(k)), value(std::move(v)) {}
    };
    using NodePtr = std::unique_ptr<Node>;

    NodePtr root_;
    std::size_t size_ = 0;
    std::size_t rotations_ = 0;  // statistics for the DSA page

    static int h(const NodePtr& n) { return n ? n->height : 0; }
    static void update(Node* n) { n->height = 1 + std::max(h(n->left), h(n->right)); }
    static int balance(const NodePtr& n) { return n ? h(n->left) - h(n->right) : 0; }

    /*        y                x
             / \              / \
            x   T3   -->     T1  y
           / \                  / \
          T1  T2               T2  T3      (right rotation)            */
    NodePtr rotateRight(NodePtr y) {
        NodePtr x = std::move(y->left);
        y->left = std::move(x->right);
        update(y.get());
        x->right = std::move(y);
        update(x.get());
        ++rotations_;
        return x;
    }

    /*      x                    y
           / \                  / \
          T1  y      -->       x   T3
             / \              / \
            T2  T3           T1  T2        (left rotation)             */
    NodePtr rotateLeft(NodePtr x) {
        NodePtr y = std::move(x->right);
        x->right = std::move(y->left);
        update(x.get());
        y->left = std::move(x);
        update(y.get());
        ++rotations_;
        return y;
    }

    NodePtr rebalance(NodePtr n) {
        update(n.get());
        int bf = balance(n);
        if (bf > 1) {                       // left heavy
            if (balance(n->left) < 0)       // LR case
                n->left = rotateLeft(std::move(n->left));
            return rotateRight(std::move(n));  // LL case
        }
        if (bf < -1) {                      // right heavy
            if (balance(n->right) > 0)      // RL case
                n->right = rotateRight(std::move(n->right));
            return rotateLeft(std::move(n));   // RR case
        }
        return n;
    }

    NodePtr insert(NodePtr n, const K& key, V& value, bool& inserted) {
        if (!n) {
            inserted = true;
            return std::make_unique<Node>(key, std::move(value));
        }
        if (key < n->key) n->left = insert(std::move(n->left), key, value, inserted);
        else if (n->key < key) n->right = insert(std::move(n->right), key, value, inserted);
        else return n;  // duplicate: unchanged
        return rebalance(std::move(n));
    }

    // Detaches the minimum node of subtree n; returns the rebalanced remainder.
    NodePtr detachMin(NodePtr n, NodePtr& minOut) {
        if (!n->left) {
            NodePtr rest = std::move(n->right);
            minOut = std::move(n);
            return rest;
        }
        n->left = detachMin(std::move(n->left), minOut);
        return rebalance(std::move(n));
    }

    NodePtr remove(NodePtr n, const K& key, bool& removed) {
        if (!n) return nullptr;
        if (key < n->key) n->left = remove(std::move(n->left), key, removed);
        else if (n->key < key) n->right = remove(std::move(n->right), key, removed);
        else {
            removed = true;
            if (!n->left) return std::move(n->right);
            if (!n->right) return std::move(n->left);
            // Two children: replace with inorder successor.
            NodePtr succ;
            NodePtr rightRest = detachMin(std::move(n->right), succ);
            succ->left = std::move(n->left);
            succ->right = std::move(rightRest);
            return rebalance(std::move(succ));
        }
        return rebalance(std::move(n));
    }

    template <typename Fn>
    static void inorderVisit(const NodePtr& n, Fn& fn) {
        if (!n) return;
        inorderVisit(n->left, fn);
        fn(n->key, n->value);
        inorderVisit(n->right, fn);
    }

    static bool checkBalanced(const NodePtr& n, int& heightOut) {
        if (!n) { heightOut = 0; return true; }
        int hl, hr;
        if (!checkBalanced(n->left, hl) || !checkBalanced(n->right, hr)) return false;
        if (hl - hr > 1 || hr - hl > 1) return false;
        if (n->left && !(n->left->key < n->key)) return false;
        if (n->right && !(n->key < n->right->key)) return false;
        heightOut = 1 + std::max(hl, hr);
        return heightOut == n->height;
    }

public:
    AVLTree() = default;

    bool insert(const K& key, V value) {
        bool inserted = false;
        root_ = insert(std::move(root_), key, value, inserted);
        if (inserted) ++size_;
        return inserted;
    }

    bool remove(const K& key) {
        bool removed = false;
        root_ = remove(std::move(root_), key, removed);
        if (removed) --size_;
        return removed;
    }

    V* search(const K& key) {
        Node* n = root_.get();
        while (n) {
            if (key < n->key) n = n->left.get();
            else if (n->key < key) n = n->right.get();
            else return &n->value;
        }
        return nullptr;
    }
    const V* search(const K& key) const { return const_cast<AVLTree*>(this)->search(key); }
    bool contains(const K& key) const { return search(key) != nullptr; }

    int height() const { return h(root_); }

    // Balance factor of the node holding key (0 if absent).
    int balanceFactor(const K& key) const {
        const Node* n = root_.get();
        while (n) {
            if (key < n->key) n = n->left.get();
            else if (n->key < key) n = n->right.get();
            else return h(n->left) - h(n->right);
        }
        return 0;
    }
    int rootBalanceFactor() const { return balance(root_); }

    template <typename Fn>
    void inorder(Fn fn) const { inorderVisit(root_, fn); }

    std::vector<K> inorderKeys() const {
        std::vector<K> keys;
        auto collect = [&](const K& k, const V&) { keys.push_back(k); };
        inorderVisit(root_, collect);
        return keys;
    }

    // Level-order snapshot (key, height, balance) for visualisation/tests.
    struct NodeInfo { K key; int height; int balance; int depth; };
    std::vector<NodeInfo> levelOrder() const {
        std::vector<NodeInfo> out;
        std::vector<std::pair<const Node*, int>> level;
        if (root_) level.push_back({root_.get(), 0});
        while (!level.empty()) {
            std::vector<std::pair<const Node*, int>> next;
            for (auto& [n, d] : level) {
                out.push_back({n->key, n->height, h(n->left) - h(n->right), d});
                if (n->left) next.push_back({n->left.get(), d + 1});
                if (n->right) next.push_back({n->right.get(), d + 1});
            }
            level.swap(next);
        }
        return out;
    }

    bool isBalanced() const {
        int ht;
        return checkBalanced(root_, ht);
    }

    std::size_t size() const noexcept { return size_; }
    bool isEmpty() const noexcept { return size_ == 0; }
    std::size_t rotationCount() const noexcept { return rotations_; }
    void clear() { root_.reset(); size_ = 0; }
};

}  // namespace dsa
