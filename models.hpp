// models.hpp
//
// The entities of the enrollment system: Student, Course, Section, plus the
// waitlist entry that sits in a section's priority queue.

#pragma once

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "data_structures.hpp"

// The input file never states credit hours per course, so every course is worth
// the same number of credits. Change this one number if the doctor says
// otherwise; nothing else in the code has to change.
const int COURSE_CREDITS = 3;

// ---------------------------------------------------------------------------
// WaitlistKey: the ordering of a waitlist.
//
// A smaller key means a stronger claim on the seat, because the waitlist is a
// min-heap. Senior first, then the earlier request, then the higher GPA.
// ---------------------------------------------------------------------------
struct WaitlistKey {
    int levelRank;     // 4 Senior, 3 Junior, 2 Sophomore, 1 Freshman
    int requestTs;     // the timestep the student asked
    double gpa;

    bool operator<(const WaitlistKey& other) const {
        if (levelRank != other.levelRank) return levelRank > other.levelRank;
        if (requestTs != other.requestTs) return requestTs < other.requestTs;
        return gpa > other.gpa;
    }
};

// One student waiting for one section.
class WaitlistEntry {
public:
    WaitlistEntry() {}

    WaitlistEntry(const std::string& sid, const std::string& level, double gpa, int requestTs)
        : sid_(sid), level_(level), gpa_(gpa), requestTs_(requestTs) {}

    const std::string& sid() const { return sid_; }
    const std::string& level() const { return level_; }
    int requestTs() const { return requestTs_; }

    WaitlistKey key() const {
        int rank = 0;
        if (level_ == "Senior") rank = 4;
        else if (level_ == "Junior") rank = 3;
        else if (level_ == "Sophomore") rank = 2;
        else if (level_ == "Freshman") rank = 1;
        return WaitlistKey{rank, requestTs_, gpa_};
    }

private:
    std::string sid_;
    std::string level_;
    double gpa_ = 0.0;
    int requestTs_ = 0;
};

// ---------------------------------------------------------------------------
// Student: who they are, what they passed, and what they are taking.
// ---------------------------------------------------------------------------
class Student {
public:
    Student() {}

    Student(const std::string& sid, const std::string& level, double gpa, int maxCredits,
            const std::vector<std::string>& completed)
        : sid_(sid), level_(level), gpa_(gpa), maxCredits_(maxCredits) {
        for (const std::string& cid : completed) completed_.insert(cid);
    }

    const std::string& sid() const { return sid_; }
    const std::string& level() const { return level_; }
    double gpa() const { return gpa_; }
    int maxCredits() const { return maxCredits_; }
    const std::unordered_set<std::string>& completed() const { return completed_; }
    const std::unordered_map<std::string, std::pair<int, int>>& enrolled() const { return enrolled_; }

    int credits() const { return static_cast<int>(enrolled_.size()) * COURSE_CREDITS; }

    bool hasTimeConflict(int start, int end) const { return schedule_.overlaps(start, end); }

    bool isEnrolledIn(const std::string& secId) const {
        return enrolled_.find(secId) != enrolled_.end();
    }

    void enroll(const std::string& secId, int start, int end) {
        enrolled_[secId] = std::make_pair(start, end);
        schedule_.add(start, end);
    }

    void drop(const std::string& secId) {
        auto it = enrolled_.find(secId);
        if (it == enrolled_.end()) return;
        schedule_.remove(it->second.first, it->second.second);
        enrolled_.erase(it);
    }

private:
    std::string sid_;
    std::string level_;
    double gpa_ = 0.0;
    int maxCredits_ = 0;
    std::unordered_set<std::string> completed_;                        // hash set of course ids
    std::unordered_map<std::string, std::pair<int, int>> enrolled_;    // section id -> time slot
    IntervalSet schedule_;                                            // the intervals of those sections
};

class Section;

// ---------------------------------------------------------------------------
// Course: its credit weight and the sections offered for it.
// ---------------------------------------------------------------------------
class Course {
public:
    Course() {}
    explicit Course(const std::string& cid) : cid_(cid) {}

    const std::string& cid() const { return cid_; }
    int credits() const { return COURSE_CREDITS; }
    std::vector<Section*>& sections() { return sections_; }
    const std::vector<Section*>& sections() const { return sections_; }

private:
    std::string cid_;
    std::vector<Section*> sections_;
};

// ---------------------------------------------------------------------------
// Section: seats, a time slot, a roster and a priority waitlist.
// ---------------------------------------------------------------------------
class Section {
public:
    Section() {}

    Section(const std::string& secId, const std::string& courseId, int capacity, int start, int end)
        : secId_(secId), courseId_(courseId), capacity_(capacity), start_(start), end_(end) {}

    const std::string& secId() const { return secId_; }
    const std::string& courseId() const { return courseId_; }
    int capacity() const { return capacity_; }
    int start() const { return start_; }
    int end() const { return end_; }
    bool isOpen() const { return open_; }
    void setOpen(bool open) { open_ = open; }

    bool isFull() const { return static_cast<int>(roster_.size()) >= capacity_; }

    std::unordered_set<std::string>& roster() { return roster_; }          // hash set of student ids
    const std::unordered_set<std::string>& roster() const { return roster_; }

    void addToWaitlist(const WaitlistEntry& entry) { waitlist_.push(entry.key(), entry); }
    const WaitlistEntry* waitlistHead() const { return waitlist_.peek(); }
    std::vector<WaitlistEntry> waitlistInOrder() const { return waitlist_.sortedItems(); }
    WaitlistEntry popWaitlist() { return waitlist_.pop(); }
    bool waitlistEmpty() const { return waitlist_.empty(); }
    void clearWaitlist() { waitlist_ = PriorityQueue<WaitlistKey, WaitlistEntry>(); }

private:
    std::string secId_;
    std::string courseId_;
    int capacity_ = 0;
    int start_ = 0;
    int end_ = 0;
    bool open_ = true;
    std::unordered_set<std::string> roster_;
    PriorityQueue<WaitlistKey, WaitlistEntry> waitlist_;
};
