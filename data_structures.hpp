// data_structures.hpp
//
// The three data structures this project is graded on, written by hand:
//
//   PriorityQueue      binary min-heap, used for the event queue and the waitlists
//   PrerequisiteGraph  directed graph of course prerequisites (adjacency lists)
//   IntervalSet        sorted set of time intervals, for timetable clashes
//
// Nothing here is a standard container doing the work: the heap, the graph and
// the interval search are all written out, because the course grades them.

#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// ---------------------------------------------------------------------------
// PriorityQueue: a binary min-heap.
//
// push() puts an item in with a key, pop() takes out the smallest key. Equal
// keys come back in the order they were pushed, which is what keeps the event
// queue in file order inside one timestep, and the waitlist first in first out
// inside one academic level.
// ---------------------------------------------------------------------------
template <typename Key, typename Item>
class PriorityQueue {
public:
    void push(const Key& key, const Item& item) {
        Entry entry;
        entry.key = key;
        entry.order = ++pushes_;
        entry.item = item;
        heap_.push_back(entry);
        siftUp(heap_.size() - 1);
    }

    Item pop() {
        Item top = heap_.front().item;
        Entry last = heap_.back();
        heap_.pop_back();
        if (!heap_.empty()) {
            heap_.front() = last;
            siftDown(0);
        }
        return top;
    }

    bool empty() const { return heap_.empty(); }
    std::size_t size() const { return heap_.size(); }

    // The smallest item, or nullptr when the heap is empty.
    const Item* peek() const { return heap_.empty() ? nullptr : &heap_.front().item; }
    Item* peekMutable() { return heap_.empty() ? nullptr : &heap_.front().item; }

    // Every item in priority order. Used by the console snapshots only.
    std::vector<Item> sortedItems() const {
        std::vector<Entry> copy = heap_;
        std::sort(copy.begin(), copy.end(), before);
        std::vector<Item> items;
        items.reserve(copy.size());
        for (const Entry& entry : copy) items.push_back(entry.item);
        return items;
    }

private:
    struct Entry {
        Key key;
        unsigned long order;   // the push order, used only to break ties
        Item item;
    };

    std::vector<Entry> heap_;
    unsigned long pushes_ = 0;

    static bool before(const Entry& a, const Entry& b) {
        if (a.key < b.key) return true;
        if (b.key < a.key) return false;
        return a.order < b.order;
    }

    void siftUp(std::size_t index) {
        while (index > 0) {
            std::size_t parent = (index - 1) / 2;
            if (!before(heap_[index], heap_[parent])) break;
            std::swap(heap_[parent], heap_[index]);
            index = parent;
        }
    }

    void siftDown(std::size_t index) {
        const std::size_t size = heap_.size();
        while (true) {
            std::size_t left = 2 * index + 1;
            std::size_t right = left + 1;
            std::size_t best = index;
            if (left < size && before(heap_[left], heap_[best])) best = left;
            if (right < size && before(heap_[right], heap_[best])) best = right;
            if (best == index) return;
            std::swap(heap_[index], heap_[best]);
            index = best;
        }
    }
};

// ---------------------------------------------------------------------------
// PrerequisiteGraph: a directed graph of courses.
//
// addEdge("CS101", "CS201") means CS101 must be completed before CS201. The
// edges are kept in both directions: nextCourses_ is the adjacency list (what a
// course unlocks) and requiredBefore_ answers "what does this course need
// first", which is the question the enrollment check asks.
// ---------------------------------------------------------------------------
class PrerequisiteGraph {
public:
    void addEdge(const std::string& before, const std::string& after) {
        nextCourses_[before];
        nextCourses_[after];
        requiredBefore_[before];
        requiredBefore_[after];
        std::vector<std::string>& unlocks = nextCourses_[before];
        if (std::find(unlocks.begin(), unlocks.end(), after) == unlocks.end()) {
            unlocks.push_back(after);
        }
        requiredBefore_[after].insert(before);
    }

    const std::unordered_set<std::string>& prerequisitesOf(const std::string& courseId) const {
        static const std::unordered_set<std::string> none;
        auto it = requiredBefore_.find(courseId);
        return it == requiredBefore_.end() ? none : it->second;
    }

    bool isSatisfied(const std::string& courseId,
                     const std::unordered_set<std::string>& completed) const {
        for (const std::string& need : prerequisitesOf(courseId)) {
            if (completed.find(need) == completed.end()) return false;
        }
        return true;
    }

private:
    std::unordered_map<std::string, std::vector<std::string>> nextCourses_;
    std::unordered_map<std::string, std::unordered_set<std::string>> requiredBefore_;
};

// ---------------------------------------------------------------------------
// IntervalSet: a sorted set of half-open intervals [start, end).
//
// The intervals are kept sorted by start time, so a timetable clash is a binary
// search instead of a walk over every enrolled section.
// ---------------------------------------------------------------------------
class IntervalSet {
public:
    bool overlaps(int start, int end) const {
        std::size_t position = lowerBound(start);
        // The first interval that starts at or after `start`.
        if (position < intervals_.size() && intervals_[position].first < end) return true;
        // The interval just before it can still run into ours.
        if (position > 0 && intervals_[position - 1].second > start) return true;
        return false;
    }

    void add(int start, int end) {
        std::size_t position = lowerBound(start);
        intervals_.insert(intervals_.begin() + position, std::make_pair(start, end));
    }

    void remove(int start, int end) {
        for (std::size_t i = 0; i < intervals_.size(); ++i) {
            if (intervals_[i].first == start && intervals_[i].second == end) {
                intervals_.erase(intervals_.begin() + i);
                return;
            }
        }
    }

    std::size_t size() const { return intervals_.size(); }

private:
    std::vector<std::pair<int, int>> intervals_;   // kept sorted by start

    // The first position whose start is not less than `start`. Hand-written
    // binary search, so the log-time lookup is visible.
    std::size_t lowerBound(int start) const {
        std::size_t low = 0;
        std::size_t high = intervals_.size();
        while (low < high) {
            std::size_t middle = (low + high) / 2;
            if (intervals_[middle].first < start) {
                low = middle + 1;
            } else {
                high = middle;
            }
        }
        return low;
    }
};
