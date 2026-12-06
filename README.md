# BPlusTree & FIFOOrderBook

![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![Header-Only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)
![Dependencies](https://img.shields.io/badge/dependencies-none-lightgrey.svg)

A lightweight, zero-dependency C++17 library featuring a cache-friendly **B+ Tree** and a **Price-Time (FIFO) Limit Order Book** designed for fast execution and a minimal binary footprint (~40 KB).

## Highlights

* **Header-Only & Zero Dependencies:** Drop `BPlusTree.h` and `FIFOOrderBook.h` directly into your project—only the C++17 standard library is required.
* **Cache-Friendly B+ Tree (`BPlusTree.h`):** Configurable minimum degree `t` allows you to tune node capacity to fit CPU cache lines, supporting in-place pointer updates, automatic node rebalancing, and fast sorted range queries.
* **FIFO Matching Engine (`FIFOOrderBook.h`):** Matches incoming orders using strict price-time priority, sweeping best price levels first and automatically pruning empty levels.
* **Minimal Footprint:** Compiles down to ~40 KB stripped binaries without external bloat.

---

## Integration

Copy `BPlusTree.h` and `FIFOOrderBook.h` into your project's include path and include them directly:

```cpp
#include "BPlusTree.h"
#include "FIFOOrderBook.h"
```

---

## Usage

### `BPlusTree.h`

```cpp
#include <iostream>
#include <vector>
#include "BPlusTree.h"

int main() {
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

    return 0;
}
```

### `FIFOOrderBook.h`

```cpp
#include "FIFOOrderBook.h"

int main() {
    // 1. Create an order book
    //    (pass true to print trades to console, or false for silent mode)
    FIFOOrderBook book(true);

    // 2. Add resting sell orders: (orderId, price, quantity)
    book.addSellOrder(1, 100.00, 10);
    book.addSellOrder(2, 100.00, 15);
    book.addSellOrder(3, 101.00, 20);

    // 3. Add a buy order: (orderId, maxPrice, quantity)
    //    Matches lowest asks first in FIFO order:
    //      - Fills Order #1 (10 @ 100.00)
    //      - Fills Order #2 (15 @ 100.00) -> deletes empty 100.00 level
    //      - Partially fills Order #3 (5 @ 101.00, leaving 15 remaining)
    book.addBuyOrder(4, 101.00, 30);

    // 4. Check how many active price levels remain in the book
    int bids = book.activeBidLevels(); // 0
    int asks = book.activeAskLevels(); // 1 (at 101.00)

    return 0;
}
```

---

## API Reference

### `BPlusTree<T>`

| Method | Description | Time Complexity |
| :--- | :--- | :--- |
| `BPlusTree(int t)` | Constructs a B+ Tree with minimum degree `t` (`t - 1` to `2t - 1` keys per node). | $O(1)$ |
| `insert(const T& key)` | Inserts `key` in sorted order and splits full nodes as needed. | $O(\log_t N)$ |
| `find(const T& key)` | Returns a pointer `T*` to the stored element for in-place modification, or `nullptr` if absent. | $O(\log_t N)$ |
| `rangeQuery(low, high)` | Returns a `std::vector<T>` of all keys in `[low, high]` in ascending order. | $O(\log_t N + K)$ |
| `remove(const T& key)` | Deletes `key` and rebalances/merges underflowing nodes automatically. | $O(\log_t N)$ |

### `FIFOOrderBook`

| Method | Description |
| :--- | :--- |
| `FIFOOrderBook(bool verbose)` | Initializes the order book. Set `verbose` to `true` to log executed trades to `stdout`. |
| `addSellOrder(id, price, qty)` | Submits a limit sell order; matches against resting bids at or above `price`, resting any remainder. |
| `addBuyOrder(id, maxPrice, qty)` | Submits a limit buy order; sweeps lowest asks up to `maxPrice` in FIFO order, resting any remainder. |
| `activeBidLevels()` | Returns the number of active bid price levels currently in the book. |
| `activeAskLevels()` | Returns the number of active ask price levels currently in the book. |

---

## Building

Compile with any C++17-compliant compiler (`g++`, `clang++`, or MSVC):

```bash
# Compile for peak execution speed
g++ -std=c++17 -O2 main.cpp -o orderbook

# Compile for minimal binary size (~40 KB)
g++ -std=c++17 -Os -s main.cpp -o orderbook_tiny
```
