#pragma once
#include <iostream>
#include <queue>
#include <vector>
#include <algorithm>
#include <memory>
#include "BPlusTree.h"

struct Order {
    int id;
    double price;
    int quantity;
};

struct PriceLevel {
    double price;
    std::shared_ptr<std::queue<Order>> orders; // Copying this is just copying an 8-byte pointer!

    PriceLevel(double p = 0.0, bool createQueue = false)
        : price(p), orders(createQueue ? std::make_shared<std::queue<Order>>() : nullptr) {}

    bool operator<(const PriceLevel& other) const { return price < other.price; }
    bool operator>(const PriceLevel& other) const { return price > other.price; }
    bool operator==(const PriceLevel& other) const { return price == other.price; }
    bool operator>=(const PriceLevel& other) const { return price >= other.price; }
    bool operator<=(const PriceLevel& other) const { return price <= other.price; }
};

class FIFOOrderBook {
private:
    BPlusTree<PriceLevel> bidsTree;
    BPlusTree<PriceLevel> asksTree;
    bool verbose;

public:
    FIFOOrderBook(bool logTrades = true)
        : bidsTree(32), asksTree(32), verbose(logTrades) {}

    void addBuyOrder(int id, double price, int quantity) {
        Order incoming{id, price, quantity};

        std::vector<PriceLevel> matchingAsks = asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(price));

        for (const PriceLevel& levelCopy : matchingAsks) {
            if (incoming.quantity == 0) break;

            PriceLevel* realLevel = asksTree.find(levelCopy);
            if (!realLevel || !realLevel->orders) continue;

            while (!realLevel->orders->empty() && incoming.quantity > 0) {
                Order& restingSell = realLevel->orders->front();
                int tradedQty = std::min(incoming.quantity, restingSell.quantity);

                if (verbose) {
                    std::cout << "[TRADE] Buy #" << incoming.id << " matched Sell #" << restingSell.id
                              << " | Qty: " << tradedQty << " @ $" << realLevel->price << "\n";
                }

                incoming.quantity -= tradedQty;
                restingSell.quantity -= tradedQty;

                if (restingSell.quantity == 0) {
                    realLevel->orders->pop();
                }
            }

            if (realLevel->orders->empty()) {
                asksTree.remove(levelCopy);
            }
        }

        if (incoming.quantity > 0) {
            PriceLevel* existingBid = bidsTree.find(PriceLevel(price));
            if (existingBid != nullptr) {
                existingBid->orders->push(incoming);
            } else {
                PriceLevel newLevel(price, true);
                newLevel.orders->push(incoming);
                bidsTree.insert(newLevel);
            }
        }
    }

    void addSellOrder(int id, double price, int quantity) {
        Order incoming{id, price, quantity};

        std::vector<PriceLevel> matchingBids = bidsTree.rangeQuery(PriceLevel(price), PriceLevel(1e9));

        for (int i = (int)matchingBids.size() - 1; i >= 0; i--) {
            if (incoming.quantity == 0) break;

            PriceLevel* realLevel = bidsTree.find(matchingBids[i]);
            if (!realLevel || !realLevel->orders) continue;

            while (!realLevel->orders->empty() && incoming.quantity > 0) {
                Order& restingBuy = realLevel->orders->front();
                int tradedQty = std::min(incoming.quantity, restingBuy.quantity);

                if (verbose) {
                    std::cout << "[TRADE] Sell #" << incoming.id << " matched Buy #" << restingBuy.id
                              << " | Qty: " << tradedQty << " @ $" << realLevel->price << "\n";
                }

                incoming.quantity -= tradedQty;
                restingBuy.quantity -= tradedQty;

                if (restingBuy.quantity == 0) {
                    realLevel->orders->pop();
                }
            }

            if (realLevel->orders->empty()) {
                bidsTree.remove(matchingBids[i]);
            }
        }

        if (incoming.quantity > 0) {
            PriceLevel* existingAsk = asksTree.find(PriceLevel(price));
            if (existingAsk != nullptr) {
                existingAsk->orders->push(incoming);
            } else {
                PriceLevel newLevel(price, true);
                newLevel.orders->push(incoming);
                asksTree.insert(newLevel);
            }
        }
    }

    int activeAskLevels() {
        return (int)asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9)).size();
    }

    // Audit 1: Sum every resting share in both trees to verify share conservation
    long long totalRestingShares() {
        long long total = 0;
        for (const auto& lvl : bidsTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9))) {
            std::queue<Order> qCopy = *(lvl.orders);
            while (!qCopy.empty()) { total += qCopy.front().quantity; qCopy.pop(); }
        }
        for (const auto& lvl : asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9))) {
            std::queue<Order> qCopy = *(lvl.orders);
            while (!qCopy.empty()) { total += qCopy.front().quantity; qCopy.pop(); }
        }
        return total;
    }

    // Audit 2: Verify highest bid < lowest ask (no crossed book!)
    double bestBid() {
        auto bids = bidsTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9));
        return bids.empty() ? -1.0 : bids.back().price;
    }

    double bestAsk() {
        auto asks = asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9));
        return asks.empty() ? -1.0 : asks.front().price;
    }

    // Audit 3: Verify every single price level queue is strictly FIFO (increasing order IDs)
    bool verifyStrictFIFO() {
        for (const auto& lvl : bidsTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9))) {
            if (lvl.orders->empty()) return false; // Empty price level leaked!
            std::queue<Order> qCopy = *(lvl.orders);
            int prevId = -1;
            while (!qCopy.empty()) {
                if (qCopy.front().id <= prevId) return false;
                prevId = qCopy.front().id;
                qCopy.pop();
            }
        }
        for (const auto& lvl : asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9))) {
            if (lvl.orders->empty()) return false; // Empty price level leaked!
            std::queue<Order> qCopy = *(lvl.orders);
            int prevId = -1;
            while (!qCopy.empty()) {
                if (qCopy.front().id <= prevId) return false;
                prevId = qCopy.front().id;
                qCopy.pop();
            }
        }
        return true;
    }

    int activeBidLevels() {
        return (int)bidsTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9)).size();
    }
};