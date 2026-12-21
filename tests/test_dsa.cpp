// Unit tests for every custom data structure and algorithm.
#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <vector>

#include "TestFramework.hpp"
#include "dsa/AVLTree.hpp"
#include "dsa/BST.hpp"
#include "dsa/CircularQueue.hpp"
#include "dsa/Graph.hpp"
#include "dsa/HashTable.hpp"
#include "dsa/LinkedList.hpp"
#include "dsa/PriorityQueue.hpp"
#include "dsa/Queue.hpp"
#include "dsa/Searching.hpp"
#include "dsa/Sorting.hpp"
#include "dsa/Stack.hpp"

using namespace dsa;

// ---------------------------------------------------------------- LinkedList
TEST(LinkedList, InsertFrontBackAndTraverse) {
    LinkedList<int> list;
    CHECK(list.isEmpty());
    list.insertBack(2);
    list.insertBack(3);
    list.insertFront(1);
    CHECK_EQ(list.size(), 3u);
    CHECK(list.toVector() == (std::vector<int>{1, 2, 3}));
    CHECK_EQ(list.front(), 1);
    CHECK_EQ(list.back(), 3);
}

TEST(LinkedList, SearchUpdateDelete) {
    LinkedList<int> list;
    for (int i = 1; i <= 5; ++i) list.insertBack(i * 10);
    CHECK(list.find([](int v) { return v == 30; }) != nullptr);
    CHECK(list.find([](int v) { return v == 99; }) == nullptr);
    CHECK(list.update([](int v) { return v == 30; }, [](int& v) { v = 33; }));
    CHECK(list.contains(33));
    CHECK(list.remove(10));   // head
    CHECK(list.remove(50));   // tail
    CHECK(!list.remove(77));  // missing
    CHECK(list.toVector() == (std::vector<int>{20, 33, 40}));
    list.insertBack(60);      // tail pointer still valid after tail removal
    CHECK_EQ(list.back(), 60);
}

TEST(LinkedList, EmptyOperationsAreSafe) {
    LinkedList<int> list;
    CHECK(!list.remove(1));
    CHECK_THROWS(list.popFront());
    CHECK_THROWS(list.front());
    LinkedList<int> copy = list;
    CHECK(copy.isEmpty());
}

TEST(LinkedList, CopyAndMove) {
    LinkedList<std::string> a;
    a.insertBack("x");
    a.insertBack("y");
    LinkedList<std::string> b = a;
    b.insertBack("z");
    CHECK_EQ(a.size(), 2u);
    CHECK_EQ(b.size(), 3u);
    LinkedList<std::string> c = std::move(b);
    CHECK_EQ(c.size(), 3u);
    CHECK(b.isEmpty());
}

// --------------------------------------------------------------------- Stack
TEST(Stack, PushPopPeekLIFO) {
    Stack<int> st;
    CHECK(st.isEmpty());
    st.push(1);
    st.push(2);
    st.push(3);
    CHECK_EQ(st.peek(), 3);
    CHECK_EQ(st.pop(), 3);
    CHECK_EQ(st.pop(), 2);
    CHECK_EQ(st.size(), 1u);
    st.push(9);
    CHECK(st.toVector() == (std::vector<int>{9, 1}));
    CHECK(st.toVectorBottomUp() == (std::vector<int>{1, 9}));
}

TEST(Stack, EmptyThrowsAndRemoveIf) {
    Stack<int> st;
    CHECK_THROWS(st.pop());
    CHECK_THROWS(st.peek());
    for (int i = 0; i < 5; ++i) st.push(i);
    CHECK(st.removeIf([](int v) { return v == 2; }));
    CHECK(st.toVector() == (std::vector<int>{4, 3, 1, 0}));
    Stack<int> copy = st;
    CHECK(copy.toVector() == st.toVector());
}

// --------------------------------------------------------------------- Queue
TEST(Queue, FIFOOrder) {
    Queue<std::string> q;
    q.enqueue("a");
    q.enqueue("b");
    q.enqueue("c");
    CHECK_EQ(q.size(), 3u);
    CHECK_EQ(q.front(), std::string("a"));
    CHECK_EQ(q.dequeue(), std::string("a"));
    CHECK_EQ(q.dequeue(), std::string("b"));
    q.enqueue("d");
    CHECK(q.toVector() == (std::vector<std::string>{"c", "d"}));
    q.dequeue();
    q.dequeue();
    CHECK(q.isEmpty());
    CHECK_THROWS(q.dequeue());
    q.enqueue("e");  // rear pointer reset correctly after emptying
    CHECK_EQ(q.front(), std::string("e"));
}

// ------------------------------------------------------------- CircularQueue
TEST(CircularQueue, WrapAroundAndFull) {
    CircularQueue<int> cq(3);
    CHECK(cq.isEmpty());
    CHECK(cq.enqueue(1));
    CHECK(cq.enqueue(2));
    CHECK(cq.enqueue(3));
    CHECK(cq.isFull());
    CHECK(!cq.enqueue(4));  // full -> rejected
    CHECK_EQ(cq.front(), 1);
    CHECK_EQ(cq.rear(), 3);
    CHECK_EQ(cq.dequeue(), 1);
    CHECK(cq.enqueue(4));   // wraps around to index 0
    CHECK_EQ(cq.rearIndex(), 0u);
    CHECK(cq.toVector() == (std::vector<int>{2, 3, 4}));
    CHECK_EQ(cq.rotate(), 2);  // front moved to rear
    CHECK(cq.toVector() == (std::vector<int>{3, 4, 2}));
}

TEST(CircularQueue, EmptyThrows) {
    CircularQueue<int> cq(2);
    CHECK_THROWS(cq.dequeue());
    CHECK_THROWS(cq.front());
    CHECK_THROWS(cq.rear());
    CHECK_THROWS(cq.rotate());
}

// ------------------------------------------------------------- PriorityQueue
struct Req {
    int severityRank;  // 0 = critical ... 3 = low
    long long time;
    int id;
};
struct ReqHigher {
    bool operator()(const Req& a, const Req& b) const {
        if (a.severityRank != b.severityRank) return a.severityRank < b.severityRank;
        return a.time < b.time;  // earlier first
    }
};

TEST(PriorityQueue, SeverityThenTimeOrdering) {
    PriorityQueue<Req, ReqHigher> pq;
    pq.insert({2, 100, 1});  // medium
    pq.insert({0, 300, 2});  // critical (later)
    pq.insert({3, 50, 3});   // low
    pq.insert({0, 200, 4});  // critical (earlier)
    pq.insert({1, 10, 5});   // high
    CHECK(pq.isValidHeap());
    CHECK_EQ(pq.peek().id, 4);
    std::vector<int> order;
    while (!pq.isEmpty()) order.push_back(pq.extractTop().id);
    CHECK(order == (std::vector<int>{4, 2, 5, 1, 3}));
    CHECK_THROWS(pq.extractTop());
    CHECK_THROWS(pq.peek());
}

TEST(PriorityQueue, HeapifyRandomData) {
    std::mt19937 rng(42);
    std::vector<int> data(500);
    for (auto& v : data) v = static_cast<int>(rng() % 10000);
    PriorityQueue<int, std::greater<int>> pq(data);
    CHECK(pq.isValidHeap());
    CHECK_EQ(pq.size(), 500u);
    std::vector<int> drained = pq.drainCopy();
    CHECK_EQ(pq.size(), 500u);  // drainCopy is non-destructive
    std::vector<int> expected = data;
    std::sort(expected.begin(), expected.end(), std::greater<int>());
    CHECK(drained == expected);
}

// ----------------------------------------------------------------------- BST
TEST(BST, InsertSearchTraversals) {
    BST<int, std::string> t;
    for (int k : {50, 30, 70, 20, 40, 60, 80}) CHECK(t.insert(k, "v" + std::to_string(k)));
    CHECK(!t.insert(40, "dup"));  // duplicate rejected
    CHECK_EQ(t.size(), 7u);
    CHECK(t.search(60) != nullptr);
    CHECK_EQ(*t.search(60), std::string("v60"));
    CHECK(t.search(65) == nullptr);
    CHECK(t.inorder() == (std::vector<int>{20, 30, 40, 50, 60, 70, 80}));
    CHECK(t.preorder() == (std::vector<int>{50, 30, 20, 40, 70, 60, 80}));
    CHECK(t.postorder() == (std::vector<int>{20, 40, 30, 60, 80, 70, 50}));
    CHECK_EQ(t.height(), 3);
}

TEST(BST, DeleteLeafOneChildTwoChildren) {
    BST<int, int> t;
    for (int k : {50, 30, 70, 20, 40, 60, 80, 65}) t.insert(k, k);
    CHECK(t.remove(20));          // leaf
    CHECK(t.remove(60));          // one child (65)
    CHECK(t.remove(50));          // two children (root) -> successor 65
    CHECK(!t.remove(999));        // missing
    CHECK(t.inorder() == (std::vector<int>{30, 40, 65, 70, 80}));
    CHECK_EQ(t.preorder().front(), 65);
    CHECK_EQ(t.size(), 5u);
}

TEST(BST, DegenerateSequentialKeysNoStackOverflow) {
    BST<int, int> t;
    for (int i = 1; i <= 20000; ++i) t.insert(i, i);  // linked-list shape
    CHECK_EQ(t.height(), 20000);
    CHECK(t.search(19999) != nullptr);
    CHECK_EQ(t.inorder().size(), 20000u);
    CHECK(t.remove(1));
}

// ------------------------------------------------------------------- AVLTree
TEST(AVLTree, RotationsKeepBalance) {
    AVLTree<int, int> t;
    // Ascending inserts would degenerate a plain BST; AVL must rotate.
    for (int i = 1; i <= 7; ++i) t.insert(i, i * 10);
    CHECK(t.isBalanced());
    CHECK_EQ(t.height(), 3);  // perfectly balanced 7-node tree
    CHECK(t.rotationCount() >= 4);
    CHECK(t.inorderKeys() == (std::vector<int>{1, 2, 3, 4, 5, 6, 7}));
    CHECK_EQ(t.levelOrder().front().key, 4);  // root after rotations
}

TEST(AVLTree, FourRotationCases) {
    {   AVLTree<int, int> ll; ll.insert(3, 0); ll.insert(2, 0); ll.insert(1, 0);  // LL
        CHECK_EQ(ll.levelOrder().front().key, 2); CHECK(ll.isBalanced()); }
    {   AVLTree<int, int> rr; rr.insert(1, 0); rr.insert(2, 0); rr.insert(3, 0);  // RR
        CHECK_EQ(rr.levelOrder().front().key, 2); CHECK(rr.isBalanced()); }
    {   AVLTree<int, int> lr; lr.insert(3, 0); lr.insert(1, 0); lr.insert(2, 0);  // LR
        CHECK_EQ(lr.levelOrder().front().key, 2); CHECK(lr.isBalanced()); }
    {   AVLTree<int, int> rl; rl.insert(1, 0); rl.insert(3, 0); rl.insert(2, 0);  // RL
        CHECK_EQ(rl.levelOrder().front().key, 2); CHECK(rl.isBalanced()); }
}

TEST(AVLTree, DeleteRebalancesAndBalanceFactor) {
    AVLTree<int, std::string> t;
    std::mt19937 rng(7);
    std::vector<int> keys;
    for (int i = 0; i < 1000; ++i) keys.push_back(i);
    std::shuffle(keys.begin(), keys.end(), rng);
    for (int k : keys) CHECK(t.insert(k, std::to_string(k)));
    CHECK(!t.insert(5, "dup"));
    CHECK(t.isBalanced());
    CHECK(t.height() <= 14);  // 1.44 log2(1000) ~ 14.4
    for (int i = 0; i < 1000; i += 2) CHECK(t.remove(i));
    CHECK(!t.remove(0));
    CHECK(t.isBalanced());
    CHECK_EQ(t.size(), 500u);
    CHECK(t.search(3) != nullptr);
    CHECK(t.search(4) == nullptr);
    CHECK(std::abs(t.balanceFactor(t.levelOrder().front().key)) <= 1);
}

// ----------------------------------------------------------------- HashTable
struct BadHash {  // forces every key into one bucket -> chaining test
    std::size_t operator()(int) const { return 7; }
};

TEST(HashTable, InsertSearchUpdateDelete) {
    HashTable<std::string, int> h;
    CHECK(h.insert("alice", 1));
    CHECK(h.insert("bob", 2));
    CHECK(!h.insert("alice", 99));  // duplicate key
    CHECK_EQ(*h.search("alice"), 1);
    CHECK(h.update("alice", 10));
    CHECK_EQ(*h.search("alice"), 10);
    CHECK(!h.update("carol", 3));
    CHECK(h.remove("bob"));
    CHECK(!h.remove("bob"));
    CHECK(h.search("bob") == nullptr);
    CHECK_EQ(h.size(), 1u);
}

TEST(HashTable, CollisionChainingWorks) {
    HashTable<int, int, BadHash> h(8);
    for (int i = 0; i < 5; ++i) CHECK(h.insert(i, i * i));
    CHECK_EQ(h.usedBuckets(), 1u);
    CHECK_EQ(h.longestChain(), 5u);
    CHECK(h.collisionCount() >= 4u);
    for (int i = 0; i < 5; ++i) CHECK_EQ(*h.search(i), i * i);
    CHECK(h.remove(2));  // middle of the chain
    CHECK(h.search(2) == nullptr);
    CHECK_EQ(*h.search(4), 16);
}

TEST(HashTable, RehashGrowsAndKeepsEntries) {
    HashTable<int, int> h(4);
    for (int i = 0; i < 1000; ++i) h.insert(i, -i);
    CHECK(h.bucketCount() >= 1000u / 0.75 / 2);
    CHECK(h.loadFactor() <= 0.75);
    for (int i = 0; i < 1000; ++i) CHECK_EQ(*h.search(i), -i);
}

// --------------------------------------------------------------------- Graph
static Graph sampleGraph() {
    Graph g;
    for (auto k : {"A", "B", "C", "D", "E", "F"}) g.addVertex(k);
    g.addEdge("A", "B", 4, 1);
    g.addEdge("A", "C", 2, 2);
    g.addEdge("B", "C", 1, 3);
    g.addEdge("B", "D", 5, 4);
    g.addEdge("C", "D", 8, 5);
    g.addEdge("C", "E", 10, 6);
    g.addEdge("D", "E", 2, 7);
    // F is isolated (unreachable)
    return g;
}

TEST(Graph, AddVertexEdgeValidation) {
    Graph g = sampleGraph();
    CHECK_EQ(g.vertexCount(), 6u);
    CHECK_EQ(g.edgeCount(), 7u);
    CHECK(!g.addEdge("A", "Z", 1));  // unknown vertex
    CHECK(!g.addEdge("A", "A", 1));  // self loop
    CHECK(!g.addEdge("A", "B", -3)); // invalid weight
    CHECK_EQ(g.addVertex("A"), 0);   // duplicate returns existing
    CHECK_EQ(g.display().size(), 6u);
}

TEST(Graph, BFSAndDFSOrder) {
    Graph g = sampleGraph();
    std::vector<int> hops;
    auto bfs = g.bfs("A", &hops);
    CHECK(bfs == (std::vector<std::string>{"A", "B", "C", "D", "E"}));
    CHECK(hops == (std::vector<int>{0, 1, 1, 2, 2}));
    auto dfs = g.dfs("A");
    CHECK(dfs == (std::vector<std::string>{"A", "B", "C", "D", "E"}));
    CHECK(g.bfs("Z").empty());
    CHECK_EQ(g.connectedComponents(), 2);
}

TEST(Graph, DijkstraShortestRoute) {
    Graph g = sampleGraph();
    auto r = g.shortestPath("A", "E");
    CHECK(r.found);
    CHECK_EQ(r.distance, 10.0);  // A-C(2) C-B(1) B-D(5) D-E(2)
    CHECK(r.path == (std::vector<std::string>{"A", "C", "B", "D", "E"}));
    CHECK(r.roadIds == (std::vector<int>{2, 3, 4, 7}));
    auto self = g.shortestPath("C", "C");
    CHECK(self.found);
    CHECK_EQ(self.distance, 0.0);
    CHECK_EQ(self.path.size(), 1u);
}

TEST(Graph, DijkstraUnreachableAndInvalid) {
    Graph g = sampleGraph();
    auto r = g.shortestPath("A", "F");
    CHECK(!r.found);
    CHECK(std::isinf(r.distance));
    CHECK(r.path.empty());
    CHECK(!g.shortestPath("A", "NOPE").found);
    CHECK(!g.shortestPath("NOPE", "A").found);
    CHECK(!g.isReachable("A", "F"));
    CHECK(g.isReachable("E", "A"));
}

// ----------------------------------------------------------------- Searching
TEST(Searching, LinearAndBinary) {
    std::vector<int> unsorted{9, 4, 7, 1, 8};
    CHECK_EQ(linearSearch(unsorted, [](int v) { return v == 7; }), 2L);
    CHECK_EQ(linearSearch(unsorted, [](int v) { return v == 5; }), -1L);
    std::vector<int> sorted{1, 3, 5, 7, 9, 11, 13};
    SearchStats st;
    CHECK_EQ(binarySearch(sorted, 11, &st), 5L);
    CHECK(st.comparisons <= 3u);
    CHECK_EQ(binarySearch(sorted, 1), 0L);
    CHECK_EQ(binarySearch(sorted, 13), 6L);
    CHECK_EQ(binarySearch(sorted, 4), -1L);
    std::vector<int> empty;
    CHECK_EQ(binarySearch(empty, 4), -1L);
    struct Rec { int id; std::string name; };
    std::vector<Rec> recs{{1001, "a"}, {1004, "b"}, {1010, "c"}};
    CHECK_EQ(binarySearch(recs, 1010, [](const Rec& r) { return r.id; }), 2L);
    CHECK_EQ(linearSearchAll(unsorted, [](int v) { return v > 5; }).size(), 3u);
}

// ------------------------------------------------------------------- Sorting
TEST(Sorting, AllAlgorithmsSortCorrectly) {
    std::mt19937 rng(2026);
    for (auto algo : {SortAlgorithm::Bubble, SortAlgorithm::Selection, SortAlgorithm::Insertion,
                      SortAlgorithm::Merge, SortAlgorithm::Quick, SortAlgorithm::Heap}) {
        for (std::size_t n : {0u, 1u, 2u, 7u, 100u, 600u}) {
            std::vector<int> data(n);
            for (auto& v : data) v = static_cast<int>(rng() % 50);  // many duplicates
            std::vector<int> expected = data;
            std::sort(expected.begin(), expected.end());
            sortWith(algo, data, [](int a, int b) { return a < b; });
            CHECK(data == expected);
        }
        // already sorted & reverse sorted inputs
        std::vector<int> asc(300), desc(300);
        for (int i = 0; i < 300; ++i) { asc[i] = i; desc[i] = 300 - i; }
        sortWith(algo, asc, std::less<int>());
        sortWith(algo, desc, std::less<int>());
        CHECK(isSorted(asc, std::less<int>()));
        CHECK(isSorted(desc, std::less<int>()));
    }
}

TEST(Sorting, MergeAndInsertionAreStable) {
    struct Item { int key; int seq; };
    std::vector<Item> items;
    for (int i = 0; i < 40; ++i) items.push_back({i % 4, i});
    auto byKey = [](const Item& a, const Item& b) { return a.key < b.key; };
    for (auto algo : {SortAlgorithm::Merge, SortAlgorithm::Insertion, SortAlgorithm::Bubble}) {
        auto copy = items;
        sortWith(algo, copy, byKey);
        for (std::size_t i = 1; i < copy.size(); ++i)
            if (copy[i].key == copy[i - 1].key) CHECK(copy[i].seq > copy[i - 1].seq);
    }
}

TEST(Sorting, StatsAndParsing) {
    std::vector<int> v{5, 4, 3, 2, 1};
    SortStats s = sortWith(SortAlgorithm::Bubble, v, std::less<int>());
    CHECK_EQ(s.comparisons, 10u);
    CHECK_EQ(s.moves, 10u);
    bool ok = false;
    CHECK(parseSortAlgorithm("quick", &ok) == SortAlgorithm::Quick);
    CHECK(ok);
    CHECK(parseSortAlgorithm("bogus", &ok) == SortAlgorithm::Merge);
    CHECK(!ok);
}
