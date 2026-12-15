// simulator.hpp
//
// The simulation engine: one clock, one event queue, and the enrollment rules.
// The five event types live here too, because each of them only does one thing:
// hand a request to the simulator.

#pragma once

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "models.hpp"

class Simulator;

// ---------------------------------------------------------------------------
// Event: a timestep and an execute() the simulator calls when the clock
// reaches that timestep. The event itself holds no rules.
// ---------------------------------------------------------------------------
class Event {
public:
    explicit Event(int ts) : ts_(ts) {}
    virtual ~Event() {}

    int ts() const { return ts_; }
    virtual void execute(Simulator& simulator) = 0;
    virtual std::string describe() const = 0;

private:
    int ts_;
};

class EnrollEvent : public Event {
public:
    EnrollEvent(int ts, const std::string& sid, const std::string& secId)
        : Event(ts), sid_(sid), secId_(secId) {}
    void execute(Simulator& simulator) override;
    std::string describe() const override { return "Enroll " + sid_ + " " + secId_; }

private:
    std::string sid_;
    std::string secId_;
};

class DropEvent : public Event {
public:
    DropEvent(int ts, const std::string& sid, const std::string& secId)
        : Event(ts), sid_(sid), secId_(secId) {}
    void execute(Simulator& simulator) override;
    std::string describe() const override { return "Drop " + sid_ + " " + secId_; }

private:
    std::string sid_;
    std::string secId_;
};

class OpenEvent : public Event {
public:
    OpenEvent(int ts, const std::string& secId, const std::string& courseId, int capacity, int start, int end)
        : Event(ts), secId_(secId), courseId_(courseId), capacity_(capacity), start_(start), end_(end) {}
    void execute(Simulator& simulator) override;
    std::string describe() const override {
        return "Open " + secId_ + " " + courseId_ + " (" + std::to_string(capacity_) + " seats)";
    }

private:
    std::string secId_;
    std::string courseId_;
    int capacity_;
    int start_;
    int end_;
};

class CloseEvent : public Event {
public:
    CloseEvent(int ts, const std::string& secId) : Event(ts), secId_(secId) {}
    void execute(Simulator& simulator) override;
    std::string describe() const override { return "Close " + secId_; }

private:
    std::string secId_;
};

class SwapEvent : public Event {
public:
    SwapEvent(int ts, const std::string& sid, const std::string& fromSec, const std::string& toSec)
        : Event(ts), sid_(sid), fromSec_(fromSec), toSec_(toSec) {}
    void execute(Simulator& simulator) override;
    std::string describe() const override {
        return "Swap " + sid_ + " " + fromSec_ + " -> " + toSec_;
    }

private:
    std::string sid_;
    std::string fromSec_;
    std::string toSec_;
};

// ---------------------------------------------------------------------------
// Stats: every counter the aggregate summary needs.
// ---------------------------------------------------------------------------
struct Stats {
    int enrollRequests = 0;
    int accepted = 0;
    int waitlisted = 0;
    int rejected = 0;
    int promotions = 0;
    std::vector<int> waitTimes;          // timesteps spent waiting, one per promotion
    int swapRequests = 0;
    int swapsDone = 0;
    std::map<std::string, int> conflicts = {
        {"Prereq", 0}, {"Conflict", 0}, {"Credits", 0}, {"Duplicate", 0}};
    std::map<std::string, std::pair<int, int>> byLevel;   // level -> (requests, accepted)

    std::pair<int, int>& levelRow(const std::string& level) { return byLevel[level]; }

    void countConflict(const std::string& reason) {
        auto it = conflicts.find(reason);
        if (it != conflicts.end()) ++it->second;
    }
};

// ---------------------------------------------------------------------------
// Simulator: holds the whole world and moves it forward one timestep at a time.
// ---------------------------------------------------------------------------
class Simulator {
public:
    // ---- building the world
    void addCourse(const std::string& cid);
    void addPrerequisite(const std::string& before, const std::string& after);
    Section& addSection(const std::string& secId, const std::string& courseId, int capacity,
                        int start, int end);
    void addStudent(const std::string& sid, const std::string& level, double gpa, int maxCredits,
                    const std::vector<std::string>& completed);
    void schedule(Event* event);        // takes ownership

    // ---- the clock
    void run();                         // silent mode: run to the end
    bool runStep();                     // one timestep; false when the queue is empty

    // ---- what the console needs to read
    int clock() const { return clock_; }
    const std::vector<std::string>& logLines() const { return logLines_; }
    const std::vector<std::string>& linesThisStep() const { return linesThisStep_; }
    const std::vector<std::string>& promotionsThisStep() const { return promotionsThisStep_; }
    const Stats& stats() const { return stats_; }
    const std::map<std::string, Student>& students() const { return students_; }
    const std::map<std::string, Course>& courses() const { return courses_; }
    const std::map<std::string, Section>& sections() const { return sections_; }
    std::vector<Event*> upcomingEvents() const { return events_.sortedItems(); }

    // ---- the requests
    void enroll(const std::string& sid, const std::string& secId);
    void drop(const std::string& sid, const std::string& secId);
    void openSection(const std::string& secId, const std::string& courseId, int capacity,
                     int start, int end);
    void closeSection(const std::string& secId);
    void swap(const std::string& sid, const std::string& fromSec, const std::string& toSec);

private:
    // ---- the rules
    std::string check(const Student& student, const Section& section);
    bool inAnotherSectionOfCourse(const Student& student, const std::string& courseId) const;
    void seat(Student& student, Section& section);
    void unseat(Student& student, Section& section);
    void reject(const std::string& action, Student& student, const std::string& secId,
                const std::string& reason);
    void promoteFrom(Section& section, const std::vector<Section*>& sources);
    void promoteFrom(Section& section) { promoteFrom(section, std::vector<Section*>{&section}); }

    std::string record(const std::string& action, const std::string& sid, const std::string& secId,
                       const std::string& result, const std::string& reason = std::string());

    // The next event due, or nullptr when the queue is empty.
    Event* nextEvent() {
        Event** slot = events_.peekMutable();
        return slot == nullptr ? nullptr : *slot;
    }

    int clock_ = 0;
    PriorityQueue<int, Event*> events_;
    std::vector<std::unique_ptr<Event>> ownedEvents_;
    std::map<std::string, Student> students_;
    std::map<std::string, Course> courses_;
    std::map<std::string, Section> sections_;
    PrerequisiteGraph prereqs_;
    std::vector<std::string> logLines_;
    Stats stats_;
    std::vector<std::string> linesThisStep_;
    std::vector<std::string> promotionsThisStep_;
};

// ---------------------------------------------------------------------------
// Building the world
// ---------------------------------------------------------------------------

inline void Simulator::addCourse(const std::string& cid) {
    if (courses_.find(cid) == courses_.end()) {
        courses_[cid] = Course(cid);
    }
}

inline void Simulator::addPrerequisite(const std::string& before, const std::string& after) {
    addCourse(before);
    addCourse(after);
    prereqs_.addEdge(before, after);
}

inline Section& Simulator::addSection(const std::string& secId, const std::string& courseId,
                                      int capacity, int start, int end) {
    addCourse(courseId);
    sections_[secId] = Section(secId, courseId, capacity, start, end);
    Section& section = sections_[secId];
    courses_[courseId].sections().push_back(&section);
    return section;
}

inline void Simulator::addStudent(const std::string& sid, const std::string& level, double gpa,
                                  int maxCredits, const std::vector<std::string>& completed) {
    for (const std::string& cid : completed) addCourse(cid);
    students_[sid] = Student(sid, level, gpa, maxCredits, completed);
}

inline void Simulator::schedule(Event* event) {
    ownedEvents_.emplace_back(event);
    events_.push(event->ts(), event);
}

// ---------------------------------------------------------------------------
// The clock
// ---------------------------------------------------------------------------

inline void Simulator::run() {
    while (runStep()) {
    }
}

inline bool Simulator::runStep() {
    if (events_.empty()) return false;
    clock_ = nextEvent()->ts();
    linesThisStep_.clear();
    promotionsThisStep_.clear();
    while (!events_.empty() && nextEvent()->ts() == clock_) {
        Event* event = events_.pop();
        event->execute(*this);
    }
    return true;
}

// ---------------------------------------------------------------------------
// Logging
// ---------------------------------------------------------------------------

inline std::string Simulator::record(const std::string& action, const std::string& sid,
                                     const std::string& secId, const std::string& result,
                                     const std::string& reason) {
    std::string line = std::to_string(clock_) + " " + action + " " + sid + " " + secId + " " + result;
    if (!reason.empty()) line += " " + reason;
    logLines_.push_back(line);
    linesThisStep_.push_back(line);
    return line;
}

// ---------------------------------------------------------------------------
// The requests
// ---------------------------------------------------------------------------

inline void Simulator::enroll(const std::string& sid, const std::string& secId) {
    auto studentIt = students_.find(sid);
    auto sectionIt = sections_.find(secId);
    ++stats_.enrollRequests;
    if (studentIt != students_.end()) stats_.levelRow(studentIt->second.level()).first++;

    if (studentIt == students_.end() || sectionIt == sections_.end()) {
        ++stats_.rejected;
        record("Enroll", sid, secId, "Rejected",
               studentIt == students_.end() ? "UnknownStudent" : "UnknownSection");
        return;
    }

    Student& student = studentIt->second;
    Section& section = sectionIt->second;

    if (!section.isOpen()) {
        reject("Enroll", student, secId, "Closed");
        return;
    }
    if (student.isEnrolledIn(secId)) {
        reject("Enroll", student, secId, "Duplicate");
        return;
    }

    std::string reason = check(student, section);
    if (!reason.empty()) {
        reject("Enroll", student, secId, reason);
        return;
    }

    if (section.isFull()) {
        section.addToWaitlist(WaitlistEntry(student.sid(), student.level(), student.gpa(), clock_));
        ++stats_.waitlisted;
        record("Enroll", sid, secId, "Waitlisted");
        return;
    }

    seat(student, section);
    ++stats_.accepted;
    stats_.levelRow(student.level()).second++;
    record("Enroll", sid, secId, "OK");
}

inline void Simulator::drop(const std::string& sid, const std::string& secId) {
    auto studentIt = students_.find(sid);
    auto sectionIt = sections_.find(secId);
    if (studentIt == students_.end() || sectionIt == sections_.end() ||
        !studentIt->second.isEnrolledIn(secId)) {
        record("Drop", sid, secId, "Rejected", "NotEnrolled");
        return;
    }
    unseat(studentIt->second, sectionIt->second);
    record("Drop", sid, secId, "OK");
    promoteFrom(sectionIt->second);
}

inline void Simulator::openSection(const std::string& secId, const std::string& courseId,
                                   int capacity, int start, int end) {
    if (sections_.find(secId) != sections_.end()) {
        record("Open", "-", secId, "Rejected", "DuplicateSection");
        return;
    }
    Section& section = addSection(secId, courseId, capacity, start, end);
    record("Open", "-", secId, "OK");

    // A new section is new capacity for that course, so students already waiting
    // for the course get the first chance at the new seats.
    std::vector<Section*> others;
    for (Section* other : courses_[courseId].sections()) {
        if (other != &section && other->isOpen()) others.push_back(other);
    }
    promoteFrom(section, others);
}

inline void Simulator::closeSection(const std::string& secId) {
    auto sectionIt = sections_.find(secId);
    if (sectionIt == sections_.end()) {
        record("Close", "-", secId, "Rejected", "UnknownSection");
        return;
    }
    Section& section = sectionIt->second;
    section.setOpen(false);
    record("Close", "-", secId, "OK");

    std::vector<std::string> enrolled;
    for (const std::string& sid : section.roster()) enrolled.push_back(sid);
    std::sort(enrolled.begin(), enrolled.end());
    for (const std::string& sid : enrolled) {
        unseat(students_[sid], section);
        record("Drop", sid, secId, "OK", "SectionClosed");
    }
    section.roster().clear();

    for (const WaitlistEntry& entry : section.waitlistInOrder()) {
        record("Cancel", entry.sid(), secId, "OK", "SectionClosed");
    }
    section.clearWaitlist();
}

inline void Simulator::swap(const std::string& sid, const std::string& fromSec,
                            const std::string& toSec) {
    ++stats_.swapRequests;
    auto studentIt = students_.find(sid);
    auto sourceIt = sections_.find(fromSec);
    auto targetIt = sections_.find(toSec);
    const std::string label = fromSec + "->" + toSec;

    if (studentIt == students_.end() || sourceIt == sections_.end() || targetIt == sections_.end()) {
        record("Swap", sid, label, "Rejected", "Unknown");
        return;
    }

    Student& student = studentIt->second;
    Section& source = sourceIt->second;
    Section& target = targetIt->second;

    if (!student.isEnrolledIn(fromSec)) {
        record("Swap", sid, label, "Rejected", "NotEnrolled");
        return;
    }
    if (!target.isOpen()) {
        record("Swap", sid, label, "Rejected", "Closed");
        return;
    }

    // Release the source for the length of the check, then either finish the
    // swap or put the student back exactly where they were. Nothing else can run
    // in between, so the pair of moves stays atomic.
    unseat(student, source);
    std::string reason = check(student, target);
    if (reason.empty() && target.isFull()) reason = "Capacity";
    if (!reason.empty()) {
        seat(student, source);
        stats_.countConflict(reason);
        record("Swap", sid, label, "Rejected", reason);
        return;
    }

    seat(student, target);
    ++stats_.swapsDone;
    record("Swap", sid, label, "OK");
    promoteFrom(source);
}

// ---------------------------------------------------------------------------
// The rules
// ---------------------------------------------------------------------------

// Empty when the student may take this section, otherwise the reason.
//
// The order is the one the brief fixes: prerequisites, then timetable, then
// credit limit. Duplicate sections of one course come after those, and seat
// capacity is checked by the caller.
inline std::string Simulator::check(const Student& student, const Section& section) {
    if (!prereqs_.isSatisfied(section.courseId(), student.completed())) return "Prereq";
    if (student.hasTimeConflict(section.start(), section.end())) return "Conflict";
    if (student.credits() + courses_[section.courseId()].credits() > student.maxCredits()) {
        return "Credits";
    }
    if (inAnotherSectionOfCourse(student, section.courseId())) return "Duplicate";
    return std::string();
}

inline bool Simulator::inAnotherSectionOfCourse(const Student& student,
                                                const std::string& courseId) const {
    for (const auto& entry : student.enrolled()) {
        auto sectionIt = sections_.find(entry.first);
        if (sectionIt != sections_.end() && sectionIt->second.courseId() == courseId) return true;
    }
    return false;
}

inline void Simulator::seat(Student& student, Section& section) {
    student.enroll(section.secId(), section.start(), section.end());
    section.roster().insert(student.sid());
}

inline void Simulator::unseat(Student& student, Section& section) {
    student.drop(section.secId());
    section.roster().erase(student.sid());
}

inline void Simulator::reject(const std::string& action, Student& student,
                              const std::string& secId, const std::string& reason) {
    ++stats_.rejected;
    stats_.countConflict(reason);
    record(action, student.sid(), secId, "Rejected", reason);
}

// Fill free seats, best candidate first.
//
// The sources default to the section's own waitlist. When a new section is
// opened the sources are the other sections of the same course, because those
// students are waiting for the course, not for one room.
inline void Simulator::promoteFrom(Section& section, const std::vector<Section*>& sources) {
    if (!section.isOpen()) return;
    for (Section* source : sources) {
        while (!section.isFull() && !source->waitlistEmpty()) {
            WaitlistEntry entry = source->popWaitlist();
            auto studentIt = students_.find(entry.sid());
            if (studentIt == students_.end()) continue;
            Student& student = studentIt->second;

            std::string reason = check(student, section);
            if (!reason.empty()) {
                // They cannot take the seat now, so the next candidate gets it.
                stats_.countConflict(reason);
                record("Promote", entry.sid(), section.secId(), "Rejected", reason);
                continue;
            }
            seat(student, section);
            ++stats_.promotions;
            stats_.waitTimes.push_back(clock_ - entry.requestTs());
            record("Promote", entry.sid(), section.secId(), "OK");
            promotionsThisStep_.push_back(entry.sid() + " -> " + section.secId());
        }
    }
}

// ---------------------------------------------------------------------------
// The events, now that the simulator is complete
// ---------------------------------------------------------------------------

inline void EnrollEvent::execute(Simulator& simulator) { simulator.enroll(sid_, secId_); }
inline void DropEvent::execute(Simulator& simulator) { simulator.drop(sid_, secId_); }
inline void OpenEvent::execute(Simulator& simulator) {
    simulator.openSection(secId_, courseId_, capacity_, start_, end_);
}
inline void CloseEvent::execute(Simulator& simulator) { simulator.closeSection(secId_); }
inline void SwapEvent::execute(Simulator& simulator) { simulator.swap(sid_, fromSec_, toSec_); }
