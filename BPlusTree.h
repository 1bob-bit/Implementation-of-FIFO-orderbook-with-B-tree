
// C++ Program to Implement B+ Tree
#include <algorithm>
#include <iostream>
#include <vector>
#pragma once
using namespace std;

// B plus tree class
template <typename T> class BPlusTree {
public:
    // structure to create a node
    struct Node {
        bool isLeaf;
        vector<T> keys;
        vector<Node*> children;
        Node* next;

        Node(bool leaf = false)
            : isLeaf(leaf)
            , next(nullptr)
        {
        }
    };

    Node* root;
    // Minimum degree (defines the range for the number of
    // keys)
    int t;

    // Function to split a child node
    void splitChild(Node* parent, int index, Node* child);

    // Function to insert a key in a non-full node
    void insertNonFull(Node* node, T key);

    // Function to remove a key from a node
    void remove(Node* node, const T& key);

    // Function to borrow a key from the previous sibling
    void borrowFromPrev(Node* node, int index);

    // Function to borrow a key from the next sibling
    void borrowFromNext(Node* node, int index);

    // Function to merge two nodes
    void merge(Node* node, int index);

    // Function to print the tree
    void printTree(Node* node, int level);

public:
    BPlusTree(int degree): root(nullptr), t(degree){}

    void insert(const T& key);
    bool search(const T& key);
    T* find(const T& key);
    void remove(const T& key);
    vector<T> rangeQuery(const T& lower, const T& upper);
    void printTree();
};

// Implementation of splitChild function
template <typename T>
void BPlusTree<T>::splitChild(Node* parent, int index,
                              Node* child)
{
    Node* newChild = new Node(child->isLeaf);
    parent->children.insert(
        parent->children.begin() + index + 1, newChild);
    parent->keys.insert(parent->keys.begin() + index,
                        child->keys[t - 1]);

    if (child->isLeaf) {newChild->keys.assign(child->keys.begin() + t - 1,
                          child->keys.end());
    }

    else {newChild->keys.assign(child->keys.begin() + t,
                          child->keys.end());
        
    }

    child->keys.resize(t - 1);

    if (!child->isLeaf) {
        newChild->children.assign(child->children.begin()
                                      + t,
                                  child->children.end());
        child->children.resize(t);
    }

    if (child->isLeaf) {
        newChild->next = child->next;
        child->next = newChild;
    }
}

// Implementation of insertNonFull function
template <typename T>
void BPlusTree<T>::insertNonFull(Node* node, T key)
{
    if (node->isLeaf) {
        node->keys.insert(upper_bound(node->keys.begin(),
                                      node->keys.end(),
                                      key),
                          key);
    }
    else {
        int i = node->keys.size() - 1;
        while (i >= 0 && key < node->keys[i]) {
            i--;
        }
        i++;
        if (node->children[i]->keys.size() == 2 * t - 1) {
            splitChild(node, i, node->children[i]);
            if (key > node->keys[i]) {
                i++;
            }
        }
        insertNonFull(node->children[i], key);
    }
}

//implementation of remove
template <typename T>
void BPlusTree<T>::remove(const T& key) {
    if (root == nullptr) return;

    remove(root, key);

    // If root lost all keys after its last two children merged
    if (root->keys.empty()) {
        Node* oldRoot = root;
        if (root->isLeaf) {
            root = nullptr;
        } else {
            root = root->children[0];
        }
        delete oldRoot;
    }
}

// Implementation of remove function
template <typename T>
void BPlusTree<T>::remove(Node* node, const T& key) {
    // 1. GROUND FLOOR: We reached a leaf -> find the key and erase it. Done!
    if (node->isLeaf) {
        for (int i = 0; i < (int)node->keys.size(); i++) {
            if (node->keys[i] == key) {
                node->keys.erase(node->keys.begin() + i);
                return;
            }
        }
        return;
    }

    // 2. UPSTAIRS: Read the signposts to pick which staircase (idx) leads to key.
    int idx = 0;
    while (idx < (int)node->keys.size() && key >= node->keys[idx]) {
        idx++;
    }

    // 3. PEEK BEFORE STEPPING: Does the room below only have the bare minimum (< t)?
    if ((int)node->children[idx]->keys.size() < t) {
        // Fix it BEFORE we step inside:
        // - Option A: Borrow 1 key from the left neighbor if it has spares (>= t)
        // - Option B: Borrow 1 key from the right neighbor if it has spares (>= t)
        // - Option C: Merge with a neighbor if both neighbors are also at the minimum
    }

    if ((int)node->children[idx]->keys.size() < t) {
        if (idx > 0 && (int)node->children[idx - 1]->keys.size() >= t) {
            borrowFromPrev(node, idx);
        } else if (idx < (int)node->children.size() - 1 && (int)node->children[idx + 1]->keys.size() >= t) {
            borrowFromNext(node, idx);
        } else {
            if (idx < (int)node->children.size() - 1) {
                merge(node, idx);
            } else {
                merge(node, idx - 1);
                idx--;
            }
        }
    }

    // Now the room below is guaranteed to have enough keys -> step down!
    remove(node->children[idx], key);
}

// Implementation of borrowFromPrev function
template <typename T>
void BPlusTree<T>::borrowFromPrev(Node* node, int index) {
    Node* child = node->children[index];
    Node* sibling = node->children[index - 1];

    if (child->isLeaf) {
        child->keys.insert(child->keys.begin(), sibling->keys.back());
        sibling->keys.pop_back();
        node->keys[index - 1] = child->keys[0];
    } else {
        child->keys.insert(child->keys.begin(), node->keys[index - 1]);
        node->keys[index - 1] = sibling->keys.back();
        sibling->keys.pop_back();

        child->children.insert(child->children.begin(), sibling->children.back());
        sibling->children.pop_back();
    }
}

// Implementation of borrowFromNext function
template <typename T>
void BPlusTree<T>::borrowFromNext(Node* node, int index) {
    Node* child = node->children[index];
    Node* sibling = node->children[index + 1];

    if (child->isLeaf) {
        child->keys.push_back(sibling->keys[0]);
        sibling->keys.erase(sibling->keys.begin());
        node->keys[index] = sibling->keys[0];
    } else {
        child->keys.push_back(node->keys[index]);
        node->keys[index] = sibling->keys[0];
        sibling->keys.erase(sibling->keys.begin());

        child->children.push_back(sibling->children[0]);
        sibling->children.erase(sibling->children.begin());
    }
}

// Implementation of merge function
template <typename T>
void BPlusTree<T>::merge(Node* node, int index) {
    Node* child = node->children[index];
    Node* sibling = node->children[index + 1];

    if (child->isLeaf) {
        // 1. Copy all keys from right leaf into left leaf (NO parent signpost pulled down!)
        child->keys.insert(child->keys.end(), sibling->keys.begin(), sibling->keys.end());

        // 2. Reconnect the leaf linked-list pointer BEFORE deleting sibling!
        child->next = sibling->next;
    } else {
        // Internal signpost nodes pull the parent separator down between them
        child->keys.push_back(node->keys[index]);
        child->keys.insert(child->keys.end(), sibling->keys.begin(), sibling->keys.end());
        child->children.insert(child->children.end(), sibling->children.begin(), sibling->children.end());
    }

    // 3. Remove the old signpost and pointer from parent, then free sibling from RAM
    node->keys.erase(node->keys.begin() + index);
    node->children.erase(node->children.begin() + index + 1);
    delete sibling;
}

// Implementation of printTree function
template <typename T>
void BPlusTree<T>::printTree(Node* node, int level)
{
    if (node != nullptr) {
        for (int i = 0; i < level; ++i) {
            cout << "  ";
        }
        for (const T& key : node->keys) {
            cout << key << " ";
        }
        cout << endl;
        for (Node* child : node->children) {
            printTree(child, level + 1);
        }
    }
}

// Implementation of printTree wrapper function
template <typename T> void BPlusTree<T>::printTree()
{
    printTree(root, 0);
}

// Implementation of search function
template <typename T> bool BPlusTree<T>::search(const T& key)
{
    Node* current = root;
    while (current != nullptr) {
        int i = 0;
        while (i < current->keys.size()
               && key > current->keys[i]) {
            i++;
        }
        if (i < current->keys.size()
            && key == current->keys[i]) {
            return true;
        }
        if (current->isLeaf) {
            return false;
        }
        current = current->children[i];
    }
    return false;
}

//implementation of find memory function 
template <typename T> T* BPlusTree<T>::find(const T& key) {
    if (root == nullptr) return nullptr;
    Node* curr = root;
    while (!curr->isLeaf) {
        int i = 0;
        while (i < (int)curr->keys.size() && key >= curr->keys[i]) {
            i++;
        }
        curr = curr->children[i];
    }
    for (int i = 0; i < (int)curr->keys.size(); i++) {
        if (curr->keys[i] == key) {
            return &curr->keys[i];
        }
    }
    return nullptr;
}

// Implementation of range query function
template <typename T>
vector<T> BPlusTree<T>::rangeQuery(const T& lower, const T& upper)
{
    vector<T> result;
    if (root == nullptr) return result;
    Node* current = root;
    while (!current->isLeaf) {
        int i = 0;
        while (i < current->keys.size()
               && lower > current->keys[i]) {
            i++;
        }
        current = current->children[i];
    }
    while (current != nullptr) {
        for (const T& key : current->keys) {
            if (key >= lower && key <= upper) {
                result.push_back(key);
            }
            if (key > upper) {
                return result;
            }
        }
        current = current->next;
    }
    return result;
}

// Implementation of insert function
template <typename T> void BPlusTree<T>::insert(const T& key)
{
    if (root == nullptr) {
        root = new Node(true);
        root->keys.push_back(key);
    }
    else {
        if (root->keys.size() == 2 * t - 1) {
            Node* newRoot = new Node();
            newRoot->children.push_back(root);
            splitChild(newRoot, 0, root);
            root = newRoot;
        }
        insertNonFull(root, key);
    }
}

