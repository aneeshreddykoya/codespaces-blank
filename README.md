# ⚡ High-Performance L2 Order Matching Engine

A low-latency, real-time Order Matching Engine built with a **C++** core for microsecond execution and a **Python (FastAPI)** backend for asynchronous web routing. 

This project simulates the core infrastructure of a financial exchange, utilizing a Price-Time Priority (FIFO) algorithm to match buy and sell orders.

## 🏗️ System Architecture

The architecture is designed to completely separate high-speed algorithmic execution from network I/O:

* **Execution Layer (C++17):** Manages the order book state in memory. Handles all limit order routing, trade matching, and order cancellations.
* **Memory Bridge (`ctypes`):** The C++ engine is compiled into a shared library (`.so` / `.dll`). The Python backend loads this library directly into its memory space using standard C-linkage, allowing cross-language function calls with near-zero serialization overhead.
* **Network Layer (FastAPI):** Exposes non-blocking REST endpoints for order ingestion and state polling.
* **Presentation Layer (HTML/JS/Tailwind):** A lightweight frontend dashboard that aggressively polls the API to render real-time changes to the L2 Order Book depth.

## 🧠 Algorithmic Optimizations & Complexity

To achieve target latency, the C++ core was designed to ensure all critical path operations run in **$O(1)$ time complexity**. Standard library containers were bypassed where dynamic memory allocation would introduce unacceptable latency jitter.

* **Intrusive Doubly-Linked Lists:** Instead of using `std::queue`, each price level is implemented as a custom intrusive doubly-linked list. This guarantees $O(1)$ time complexity for adding new orders (tail insertion) and $O(1)$ for order cancellations anywhere in the queue (pointer unhooking).
* **Memory Pooling:** Dynamic heap allocation (calling `new` or `malloc`) during runtime is a massive bottleneck. The engine pre-allocates a massive contiguous block of `Order` structs at startup. New orders simply claim a pointer from the pool in $O(1)$ time.
* **Fixed-Point Pricing:** Floating-point arithmetic (`float` / `double`) is entirely avoided to prevent precision loss and IEEE-754 calculation overhead. Prices are parsed and stored as scaled `uint32_t` integers.
* **Instant Order Lookup:** An `std::unordered_map` tracks active order IDs to memory pointers, allowing instant retrieval and cancellation without traversing the price trees.

## 🚀 How to Run Locally

**1. Clone the repository:**
```bash
git clone [https://github.com/aneeshreddykoya/High-Performance-Order-Matching-Engine.git](https://github.com/aneeshreddykoya/High-Performance-Order-Matching-Engine.git)
cd High-Performance-Order-Matching-Engine
```

**2. Compile the C++ Core:**

*Linux / macOS (or GitHub Codespaces):*
```bash
g++ -O3 -shared -fPIC -o libengine.so engine.cpp
```

*Windows (MinGW-w64):*
```bash
g++ -O3 -shared -o engine.dll engine.cpp
```

**3. Install Python Dependencies:**
```bash
pip install -r requirements.txt
```

**4. Start the Application Server:**
```bash
python -m uvicorn app:app --reload
```
Navigate to `http://127.0.0.1:8000` to interact with the live matching engine dashboard.

## 🛠️ Tech Stack
* **Core Logic:** C++
* **Backend API:** Python, FastAPI, Uvicorn
* **Interoperability:** Python `ctypes`
* **Frontend:** Vanilla JavaScript, HTML5, TailwindCSS
