#pragma once
// =============================================================================
//  BST<K, V> - custom (unbalanced) binary search tree
//
//  Used in the application for:
//    * Ordered index of emergency records keyed by numeric emergency ID
//      (EmergencyManager::idIndex_). Inorder traversal yields IDs in ascending
//      order; that sorted sequence feeds the binary-search lookup and the
//      "sort by ID" listing without an extra sort.
//
//  All operations are written iteratively. Emergency IDs are generated in
//  increasing order, which makes an unbalanced BST degenerate towards a
//  linked list (height ~ n). The DSA page shows this height next to the AVL
//  tree height as a teaching comparison; iterative code means a tall tree can
//  never overflow the call stack.
//
//  Complexity: insert / search / remove O(h), traversals O(n).
// =============================================================================
#include <cstddef>
#include <utility>
#include <vector>

#include "dsa/Stack.hpp"

namespace dsa {

template <typename K, typename V>
class BST {
    struct Node {
        K key;
        V value;
        Node* left = nullptr;
        Node* right = nullptr;
        Node(K k, V v) : key(std::move(k)), value(std::move(v)) {}
    };

    Node* root_ = nullptr;
    std::size_t size_ = 0;

    void destroy() noexcept {
        // Iterative post-order free using our Stack.
        if (!root_) return;
        Stack<Node*> st;
        st.push(root_);
        while (!st.isEmpty()) {
            Node* n = st.pop();
            if (n->left) st.push(n->left);
            if (n->right) st.push(n->right);
            delete n;
        }
        root_ = nullptr;
        size_ = 0;
    }

public:
    BST() = default;
    ~BST() { destroy(); }
    BST(const BST&) = delete;
    BST& operator=(const BST&) = delete;
    BST(BST&& o) noexcept : root_(std::exchange(o.root_, nullptr)), size_(std::exchange(o.size_, 0)) {}
    BST& operator=(BST&& o) noexcept {
        if (this != &o) {
            destroy();
            root_ = std::exchange(o.root_, nullptr);
            size_ = std::exchange(o.size_, 0);
        }
        return *this;
    }

    // Returns false (and leaves the tree unchanged) on a duplicate key.
    bool insert(const K& key, V value) {
        Node** link = &root_;
        while (*link) {
            if (key < (*link)->key) link = &(*link)->left;
            else if ((*link)->key < key) link = &(*link)->right;
            else return false;  // duplicate
        }
        *link = new Node(key, std::move(value));
        ++size_;
        return true;
    }

    V* search(const K& key) {
        Node* n = root_;
        while (n) {
            if (key < n->key) n = n->left;
            else if (n->key < key) n = n->right;
            else return &n->value;
        }
        return nullptr;
    }
    const V* search(const K& key) const { return const_cast<BST*>(this)->search(key); }
    bool contains(const K& key) const { return search(key) != nullptr; }

    // Standard BST deletion:
    //   leaf -> unlink; one child -> splice child up;
    //   two children -> copy inorder successor, then delete successor node.
    bool remove(const K& key) {
        Node** link = &root_;
        while (*link && !(!(key < (*link)->key) && !((*link)->key < key))) {
            link = key < (*link)->key ? &(*link)->left : &(*link)->right;
        }
        Node* target = *link;
        if (!target) return false;

        if (target->left && target->right) {
            // Find inorder successor (leftmost in right subtree).
            Node** succLink = &target->right;
            while ((*succLink)->left) succLink = &(*succLink)->left;
            Node* succ = *succLink;
            target->key = std::move(succ->key);
            target->value = std::move(succ->value);
            *succLink = succ->right;
            delete succ;
        } else {
            *link = target->left ? target->left : target->right;
            delete target;
        }
        --size_;
        return true;
    }

    // ---- traversals (iterative, using dsa::Stack) --------------------------
    std::vector<K> inorder() const {
        std::vector<K> out;
        Stack<Node*> st;
        Node* cur = root_;
        while (cur || !st.isEmpty()) {
            while (cur) {
                st.push(cur);
                cur = cur->left;
            }
            cur = st.pop();
            out.push_back(cur->key);
            cur = cur->right;
        }
        return out;
    }

    std::vector<K> preorder() const {
        std::vector<K> out;
        if (!root_) return out;
        Stack<Node*> st;
        st.push(root_);
        while (!st.isEmpty()) {
            Node* n = st.pop();
            out.push_back(n->key);
            if (n->right) st.push(n->right);
            if (n->left) st.push(n->left);
        }
        return out;
    }

    std::vector<K> postorder() const {
        // Two-stack method: reverse of (root, right, left).
        std::vector<K> out;
        if (!root_) return out;
        Stack<Node*> st, rev;
        st.push(root_);
        while (!st.isEmpty()) {
            Node* n = st.pop();
            rev.push(n);
            if (n->left) st.push(n->left);
            if (n->right) st.push(n->right);
        }
        while (!rev.isEmpty()) out.push_back(rev.pop()->key);
        return out;
    }

    // Height measured in nodes (empty tree = 0), computed iteratively by levels.
    int height() const {
        if (!root_) return 0;
        int h = 0;
        std::vector<Node*> level{root_};
        while (!level.empty()) {
            ++h;
            std::vector<Node*> next;
            for (Node* n : level) {
                if (n->left) next.push_back(n->left);
                if (n->right) next.push_back(n->right);
            }
            level.swap(next);
        }
        return h;
    }

    std::size_t size() const noexcept { return size_; }
    bool isEmpty() const noexcept { return size_ == 0; }
    void clear() noexcept { destroy(); }
};

}  // namespace dsa
