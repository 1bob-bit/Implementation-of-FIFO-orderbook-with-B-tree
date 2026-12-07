#pragma once
#include <iostream>
#include <list>
#include <unordered_map>
#include <memory>
#include <vector>
#include <algorithm>
#include <cmath>
#include "BPlusTree.h"


struct Order {
    int id;
    int ownerId;
    double price;
    long long quantity;
    
};

struct Trade {
    int buyOrderId;     
    int sellOrderId;    
    int buyerId;        
    int sellerId;       
    double price;       
    long long quantity; 
};

struct DepthLevel {
    double price;
    long long totalQuantity;
    size_t orderCount;
};

struct DepthSnapshot {
    std::vector<DepthLevel> asks; // Sorted lowest ask -> highest ask
    std::vector<DepthLevel> bids; // Sorted highest bid -> lowest bid
};

struct PriceLevel {
    double price;
    std::shared_ptr<std::list<Order>> orders;

    PriceLevel(double p = 0.0, bool createList = false)
        : price(p), orders(createList ? std::make_shared<std::list<Order>>() : nullptr) {}

    bool operator<(const PriceLevel& other) const { return price < other.price; }
    bool operator>(const PriceLevel& other) const { return price > other.price; }
    bool operator==(const PriceLevel& other) const { return price == other.price; }
    bool operator>=(const PriceLevel& other) const { return price >= other.price; }
    bool operator<=(const PriceLevel& other) const { return price <= other.price; }
};

struct OrderLocation {
    bool isBuy;
    double price;
    std::list<Order>::iterator orderIt;
};

class FIFOOrderBook {
private:
    BPlusTree<PriceLevel> bidsTree;
    BPlusTree<PriceLevel> asksTree;
    bool verbose;
    std::unordered_map<int, OrderLocation> orderIndex;

public:
    FIFOOrderBook(bool logTrades = true)
        : bidsTree(32), asksTree(32), verbose(logTrades) {}

    std::vector<Trade> addBuyOrder(int id, int ownerId, double price, long long quantity) {
        std::vector<Trade> trades;

        if (!std::isfinite(price) || price <= 0.0 || quantity <= 0) return trades;
        if (orderIndex.find(id) != orderIndex.end()) return trades;

        Order incoming{id, ownerId, price, quantity};

        std::vector<PriceLevel> matchingAsks = asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(price));

        for (const PriceLevel& levelCopy : matchingAsks) {
            if (incoming.quantity == 0) break;

            PriceLevel* realLevel = asksTree.find(levelCopy);
            if (!realLevel || !realLevel->orders) continue;

            while (!realLevel->orders->empty() && incoming.quantity > 0) {
                Order& restingSell = realLevel->orders->front();
                long long tradedQty = std::min(incoming.quantity, restingSell.quantity);

                trades.push_back(Trade{
                    incoming.id,
                    restingSell.id,
                    incoming.ownerId,
                    restingSell.ownerId,
                    realLevel->price,
                    tradedQty
                });

                if (verbose) {
                    std::cout << "[TRADE] Buy #" << incoming.id << " (Owner " << incoming.ownerId << ")"
                              << " matched Sell #" << restingSell.id << " (Owner " << restingSell.ownerId << ")"
                              << " | Qty: " << tradedQty << " @ $" << realLevel->price << "\n";
                }

                incoming.quantity -= tradedQty;
                restingSell.quantity -= tradedQty;

                if (restingSell.quantity == 0) {
                    orderIndex.erase(restingSell.id);
                    realLevel->orders->pop_front();
                }
            }

            if (realLevel->orders->empty()) {
                asksTree.remove(levelCopy);
            }
        }

        if (incoming.quantity > 0) {
            PriceLevel* existingBid = bidsTree.find(PriceLevel(price));
            if (existingBid != nullptr) {
                existingBid->orders->push_back(incoming);
                orderIndex[incoming.id] = {true, price, std::prev(existingBid->orders->end())};
            } else {
                PriceLevel newLevel(price, true);
                newLevel.orders->push_back(incoming);
                orderIndex[incoming.id] = {true, price, std::prev(newLevel.orders->end())};
                bidsTree.insert(newLevel);
            }
        }

        return trades;
    }

    // 3-argument shortcut overload (defaults ownerId = 0 for older tests)
    std::vector<Trade> addBuyOrder(int id, double price, long long quantity) {
        return addBuyOrder(id, 0, price, quantity);
    }

   std::vector<Trade> addSellOrder(int id, int ownerId, double price, long long quantity) {
        std::vector<Trade> trades;

        if (!std::isfinite(price) || price <= 0.0 || quantity <= 0) return trades;
        if (orderIndex.find(id) != orderIndex.end()) return trades;

        Order incoming{id, ownerId, price, quantity};

        std::vector<PriceLevel> matchingBids = bidsTree.rangeQuery(PriceLevel(price), PriceLevel(1e9));

        for (int i = (int)matchingBids.size() - 1; i >= 0; i--) {
            if (incoming.quantity == 0) break;

            PriceLevel* realLevel = bidsTree.find(matchingBids[i]);
            if (!realLevel || !realLevel->orders) continue;

            while (!realLevel->orders->empty() && incoming.quantity > 0) {
                Order& restingBuy = realLevel->orders->front();
                long long tradedQty = std::min(incoming.quantity, restingBuy.quantity);

                // restingBuy is the buyer, incoming is the seller
                trades.push_back(Trade{
                    restingBuy.id,
                    incoming.id,
                    restingBuy.ownerId,
                    incoming.ownerId,
                    realLevel->price,
                    tradedQty
                });

                if (verbose) {
                    std::cout << "[TRADE] Sell #" << incoming.id << " (Owner " << incoming.ownerId << ")"
                              << " matched Buy #" << restingBuy.id << " (Owner " << restingBuy.ownerId << ")"
                              << " | Qty: " << tradedQty << " @ $" << realLevel->price << "\n";
                }

                incoming.quantity -= tradedQty;
                restingBuy.quantity -= tradedQty;

                if (restingBuy.quantity == 0) {
                    orderIndex.erase(restingBuy.id);
                    realLevel->orders->pop_front();
                }
            }

            if (realLevel->orders->empty()) {
                bidsTree.remove(matchingBids[i]);
            }
        }

        if (incoming.quantity > 0) {
            PriceLevel* existingAsk = asksTree.find(PriceLevel(price));
            if (existingAsk != nullptr) {
                existingAsk->orders->push_back(incoming);
                orderIndex[incoming.id] = {false, price, std::prev(existingAsk->orders->end())};
            } else {
                PriceLevel newLevel(price, true);
                newLevel.orders->push_back(incoming);
                orderIndex[incoming.id] = {false, price, std::prev(newLevel.orders->end())};
                asksTree.insert(newLevel);
            }
        }

        return trades;
    }

    // 3-argument shortcut overload (defaults ownerId = 0 for older tests)
    std::vector<Trade> addSellOrder(int id, double price, long long quantity) {
        return addSellOrder(id, 0, price, quantity);
    }
    
    std::vector<Trade> marketBuy(int id, int ownerId, long long quantity) {
        std::vector<Trade> trades;

        // Still block invalid quantities or duplicate active ticket IDs
        if (quantity <= 0) return trades;
        if (orderIndex.find(id) != orderIndex.end()) return trades;

        long long remainingQty = quantity;

        // Grab all active ask levels sorted lowest -> highest
        std::vector<PriceLevel> allAsks = asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e12));

        for (const PriceLevel& levelCopy : allAsks) {
            if (remainingQty == 0) break;

            PriceLevel* realLevel = asksTree.find(levelCopy);
            if (!realLevel || !realLevel->orders) continue;

            while (!realLevel->orders->empty() && remainingQty > 0) {
                Order& restingSell = realLevel->orders->front();
                long long tradedQty = std::min(remainingQty, restingSell.quantity);

                trades.push_back(Trade{
                    id,
                    restingSell.id,
                    ownerId,
                    restingSell.ownerId,
                    realLevel->price,
                    tradedQty
                });

                if (verbose) {
                    std::cout << "[MARKET BUY] Order #" << id << " (Owner " << ownerId << ")"
                              << " matched Sell #" << restingSell.id << " (Owner " << restingSell.ownerId << ")"
                              << " | Qty: " << tradedQty << " @ $" << realLevel->price << "\n";
                }

                remainingQty -= tradedQty;
                restingSell.quantity -= tradedQty;

                if (restingSell.quantity == 0) {
                    orderIndex.erase(restingSell.id);
                    realLevel->orders->pop_front();
                }
            }

            if (realLevel->orders->empty()) {
                asksTree.remove(levelCopy);
            }
        }

        // Notice: No resting block here! Any unfilled remainingQty is discarded.
        return trades;
    }

    
    std::vector<Trade> marketSell(int id, int ownerId, long long quantity) {
        std::vector<Trade> trades;

        if (quantity <= 0) return trades;
        if (orderIndex.find(id) != orderIndex.end()) return trades;

        long long remainingQty = quantity;

        // Grab all active bid levels, then iterate backwards (highest -> lowest)
        std::vector<PriceLevel> allBids = bidsTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e12));

        for (int i = (int)allBids.size() - 1; i >= 0; i--) {
            if (remainingQty == 0) break;

            PriceLevel* realLevel = bidsTree.find(allBids[i]);
            if (!realLevel || !realLevel->orders) continue;

            while (!realLevel->orders->empty() && remainingQty > 0) {
                Order& restingBuy = realLevel->orders->front();
                long long tradedQty = std::min(remainingQty, restingBuy.quantity);

                trades.push_back(Trade{
                    restingBuy.id,
                    id,
                    restingBuy.ownerId,
                    ownerId,
                    realLevel->price,
                    tradedQty
                });

                if (verbose) {
                    std::cout << "[MARKET SELL] Order #" << id << " (Owner " << ownerId << ")"
                              << " matched Buy #" << restingBuy.id << " (Owner " << restingBuy.ownerId << ")"
                              << " | Qty: " << tradedQty << " @ $" << realLevel->price << "\n";
                }

                remainingQty -= tradedQty;
                restingBuy.quantity -= tradedQty;

                if (restingBuy.quantity == 0) {
                    orderIndex.erase(restingBuy.id);
                    realLevel->orders->pop_front();
                }
            }

            if (realLevel->orders->empty()) {
                bidsTree.remove(allBids[i]);
            }
        }

        // Notice: No resting block here! Any unfilled remainingQty is discarded.
        return trades;
    }

    bool cancelOrder(int orderId) {
        auto mapIt = orderIndex.find(orderId);
        if (mapIt == orderIndex.end()) {
            return false;
        }

        OrderLocation loc = mapIt->second;
        PriceLevel* level = loc.isBuy
            ? bidsTree.find(PriceLevel(loc.price))
            : asksTree.find(PriceLevel(loc.price));

        if (level && level->orders) {
            level->orders->erase(loc.orderIt);

            if (level->orders->empty()) {
                if (loc.isBuy) bidsTree.remove(PriceLevel(loc.price));
                else           asksTree.remove(PriceLevel(loc.price));
            }
        }

        orderIndex.erase(mapIt);
        return true;
    }

    int activeAskLevels() {
        return (int)asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9)).size();
    }

    long long totalRestingShares() {
        long long total = 0;
        for (const auto& lvl : bidsTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9))) {
            for (const auto& ord : *(lvl.orders)) total += ord.quantity;
        }
        for (const auto& lvl : asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9))) {
            for (const auto& ord : *(lvl.orders)) total += ord.quantity;
        }
        return total;
    }

    double bestBid() {
        auto bids = bidsTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9));
        return bids.empty() ? -1.0 : bids.back().price;
    }

    double bestAsk() {
        auto asks = asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9));
        return asks.empty() ? -1.0 : asks.front().price;
    }


    bool verifyStrictFIFO() {
        for (const auto& lvl : bidsTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9))) {
            if (lvl.orders->empty()) return false;
            int prevId = -1;
            for (const auto& ord : *(lvl.orders)) {
                if (ord.id <= prevId) return false;
                prevId = ord.id;
            }
        }
        for (const auto& lvl : asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9))) {
            if (lvl.orders->empty()) return false;
            int prevId = -1;
            for (const auto& ord : *(lvl.orders)) {
                if (ord.id <= prevId) return false;
                prevId = ord.id;
            }
        }
        return true;
    }

    int activeBidLevels() {
        return (int)bidsTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9)).size();
    }

    DepthSnapshot getDepthSnapshot(int maxLevels = 10) {
        DepthSnapshot snap;
        if (maxLevels <= 0) return snap;

        // 1. Top Asks (ascending: index 0 is best/lowest ask)
        std::vector<PriceLevel> allAsks = asksTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9));
        for (size_t i = 0; i < allAsks.size() && (int)snap.asks.size() < maxLevels; i++) {
            if (!allAsks[i].orders || allAsks[i].orders->empty()) continue;
            long long qty = 0;
            for (const auto& o : *allAsks[i].orders) qty += o.quantity;
            snap.asks.push_back({allAsks[i].price, qty, allAsks[i].orders->size()});
        }

        // 2. Top Bids (descending: back of rangeQuery is best/highest bid)
        std::vector<PriceLevel> allBids = bidsTree.rangeQuery(PriceLevel(0.0), PriceLevel(1e9));
        for (int i = (int)allBids.size() - 1; i >= 0 && (int)snap.bids.size() < maxLevels; i--) {
            if (!allBids[i].orders || allBids[i].orders->empty()) continue;
            long long qty = 0;
            for (const auto& o : *allBids[i].orders) qty += o.quantity;
            snap.bids.push_back({allBids[i].price, qty, allBids[i].orders->size()});
        }

        return snap;
    }
};
