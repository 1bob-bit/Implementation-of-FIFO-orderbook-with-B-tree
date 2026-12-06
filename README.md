# BPlusTree & FIFOOrderBook

## `BPlusTree.h`

#include <iostream>
#include <vector>
#include "BPlusTree.h"

// 1. Create a tree holding ints with minimum degree t = 32
//    (each node holds 31 to 63 keys; 16–32 works great for speed)
BPlusTree<int> tree(32);

// 2. Insert items (automatically sorted in the leaves)
tree.insert(50);
tree.insert(10);
tree.insert(30);
tree.insert(20);

// 3. Look up a single item and modify it in place via pointer
int* ptr = tree.find(30);
if (ptr != nullptr) {
    std::cout << "Found: " << *ptr << "\n";
}

// 4. Range query: grab everything between 15 and 50 in sorted order
std::vector<int> slice = tree.rangeQuery(15, 50);
for (int x : slice) {
    std::cout << x << " "; // Prints: 20 30 50
}
std::cout << "\n";

// 5. Remove an item (automatically rebalances/merges nodes)
tree.remove(30);


## `FIFOOrderBook.h`


#include "FIFOOrderBook.h"

// 1. Create an order book
//    (pass true to print trades to console, or false for silent mode)
FIFOOrderBook book(true);

// 2. Add resting sell orders: (orderId, price, quantity)
book.addSellOrder(1, 100.00, 10);
book.addSellOrder(2, 100.00, 15);
book.addSellOrder(3, 101.00, 20);

// 3. Add a buy order: (orderId, maxPrice, quantity)
//    (matches lowest asks first in FIFO order, then auto-deletes empty price levels)
book.addBuyOrder(4, 101.00, 30);

// 4. Check how many active price levels remain in the book
int bids = book.activeBidLevels();
int asks = book.activeAskLevels();


## Build


# Compile for peak execution speed
g++ -std=c++17 -O2 main.cpp -o orderbook

# Compile for minimal binary size (~40 KB)
g++ -std=c++17 -Os -s main.cpp -o orderbook_tiny
