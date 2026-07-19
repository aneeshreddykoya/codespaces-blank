#include <iostream>
#include <unordered_map>
#include <map>
#include <vector>
#include <stdint.h>

// Fixed-point pricing (e.g., 10050 = $100.50) to prevent floating-point rounding errors
struct Order {
    uint64_t id;
    uint32_t price;
    uint32_t quantity;
    bool isBuy;
    Order* prev = nullptr;
    Order* next = nullptr;
};

// Intrusive Doubly Linked List for O(1) inserts at tail and deletes from anywhere
class PriceLevel {
public:
    Order* head = nullptr;
    Order* tail = nullptr;

    void append(Order* order) {
        if (!head) {
            head = tail = order;
            order->prev = order->next = nullptr;
        } else {
            tail->next = order;
            order->prev = tail;
            order->next = nullptr;
            tail = order;
        }
    }

    void remove(Order* order) {
        if (order->prev) order->prev->next = order->next;
        if (order->next) order->next->prev = order->prev;
        if (order == head) head = order->next;
        if (order == tail) tail = order->prev;
        order->prev = order->next = nullptr;
    }

    bool empty() const { return head == nullptr; }
};

class OrderBook {
private:
    std::map<uint32_t, PriceLevel, std::greater<uint32_t>> bids; // Highest buy first
    std::map<uint32_t, PriceLevel, std::less<uint32_t>> asks;    // Lowest sell first
    std::unordered_map<uint64_t, Order*> orderMap;

    // Simple Memory Pool to prevent runtime heap allocation delays
    std::vector<Order> memoryPool;
    size_t poolIndex = 0;

    Order* allocateOrder(uint64_t id, uint32_t price, uint32_t qty, bool isBuy) {
        if (poolIndex >= memoryPool.size()) {
            memoryPool.resize(memoryPool.size() == 0 ? 100000 : memoryPool.size() * 2);
        }
        Order* order = &memoryPool[poolIndex++];
        order->id = id;
        order->price = price;
        order->quantity = qty;
        order->isBuy = isBuy;
        order->prev = order->next = nullptr;
        return order;
    }

public:
    OrderBook() { memoryPool.resize(100000); }

    void limitOrder(uint64_t id, uint32_t price, uint32_t qty, bool isBuy) {
        if (isBuy) {
            // Match with existing Asks
            while (qty > 0 && !asks.empty()) {
                auto it = asks.begin();
                if (it->first > price) break; // Best ask is higher than our buy price

                PriceLevel& level = it->second;
                while (qty > 0 && !level.empty()) {
                    Order* matchOrder = level.head;
                    if (qty >= matchOrder->quantity) {
                        qty -= matchOrder->quantity;
                        orderMap.erase(matchOrder->id);
                        level.remove(matchOrder);
                    } else {
                        matchOrder->quantity -= qty;
                        qty = 0;
                    }
                }
                if (level.empty()) asks.erase(it);
            }
            // Rest remainder in Bids
            if (qty > 0) {
                Order* newOrder = allocateOrder(id, price, qty, isBuy);
                bids[price].append(newOrder);
                orderMap[id] = newOrder;
            }
        } else {
            // Match with existing Bids
            while (qty > 0 && !bids.empty()) {
                auto it = bids.begin();
                if (it->first < price) break; // Best bid is lower than our sell price

                PriceLevel& level = it->second;
                while (qty > 0 && !level.empty()) {
                    Order* matchOrder = level.head;
                    if (qty >= matchOrder->quantity) {
                        qty -= matchOrder->quantity;
                        orderMap.erase(matchOrder->id);
                        level.remove(matchOrder);
                    } else {
                        matchOrder->quantity -= qty;
                        qty = 0;
                    }
                }
                if (level.empty()) bids.erase(it);
            }
            // Rest remainder in Asks
            if (qty > 0) {
                Order* newOrder = allocateOrder(id, price, qty, isBuy);
                asks[price].append(newOrder);
                orderMap[id] = newOrder;
            }
        }
    }

    void cancelOrder(uint64_t id) {
        auto it = orderMap.find(id);
        if (it == orderMap.end()) return;

        Order* order = it->second;
        if (order->isBuy) {
            bids[order->price].remove(order);
            if (bids[order->price].empty()) bids.erase(order->price);
        } else {
            asks[order->price].remove(order);
            if (asks[order->price].empty()) asks.erase(order->price);
        }
        orderMap.erase(it);
    }

    // Exports top depth levels into raw arrays for C-compatibility
    int getDepth(uint32_t* prices, uint32_t* quantities, bool isBuy, int maxLevels) {
        int count = 0;
        if (isBuy) {
            for (auto const& pair : bids) { 
                if (count >= maxLevels) break;
                uint32_t totalQty = 0;
                Order* curr = pair.second.head;
                while (curr) { totalQty += curr->quantity; curr = curr->next; }
                prices[count] = pair.first; 
                quantities[count] = totalQty;
                count++;
            }
        } else {
            for (auto const& pair : asks) { 
                if (count >= maxLevels) break;
                uint32_t totalQty = 0;
                Order* curr = pair.second.head;
                while (curr) { totalQty += curr->quantity; curr = curr->next; }
                prices[count] = pair.first; 
                quantities[count] = totalQty;
                count++;
            }
        }
        return count;
    }
};

// C Linkage APIs for seamless loading into Python via ctypes
extern "C" {
    OrderBook* create_engine() { return new OrderBook(); }
    void process_order(OrderBook* obj, uint64_t id, uint32_t price, uint32_t qty, bool isBuy) {
        obj->limitOrder(id, price, qty, isBuy);
    }
    void cancel_order(OrderBook* obj, uint64_t id) {
        obj->cancelOrder(id);
    }
    int get_depth(OrderBook* obj, uint32_t* prices, uint32_t* quantities, bool isBuy, int maxLevels) {
        return obj->getDepth(prices, quantities, isBuy, maxLevels);
    }
}