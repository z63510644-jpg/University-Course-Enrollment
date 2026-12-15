// main.cpp
//
// University Course Enrollment System - a discrete-event simulation.
//
// Build:
//     g++ -std=c++17 -O2 -o enrollment main.cpp
//
// Run:
//     ./enrollment sample_input.txt                  silent mode, writes output.txt
//     ./enrollment sample_input.txt --interactive    step timestep by timestep
//
// On Windows the executable is enrollment.exe, so it is .\enrollment.exe.

#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "simulator.hpp"

namespace {

const int UPCOMING_EVENTS_SHOWN = 5;
const char* const LEVEL_ORDER[] = {"Senior", "Junior", "Sophomore", "Freshman"};

std::string oneDecimal(double value) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << value;
    return out.str();
}

std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return std::string();
    std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

// ---------------------------------------------------------------------------
// Reading the input file, in the format the brief fixes:
//
//     C S
//     P                       how many prerequisite lines follow
//     <u v> ...               u must be completed before v
//     CS                      how many section lines follow
//     <SecID CID Capacity Start End> ...
//     <SID Level GPA MaxCredits K c1 ... cK> ...   one line per student
//     M                       how many event lines follow
//     <event lines> ...
// ---------------------------------------------------------------------------

Event* readEvent(const std::string& line) {
    std::istringstream parts(line);
    std::string code;
    parts >> code;
    if (code == "E") {
        int ts; std::string sid, secId;
        parts >> ts >> sid >> secId;
        return new EnrollEvent(ts, sid, secId);
    }
    if (code == "D") {
        int ts; std::string sid, secId;
        parts >> ts >> sid >> secId;
        return new DropEvent(ts, sid, secId);
    }
    if (code == "O") {
        int ts, capacity, start, end; std::string secId, courseId;
        parts >> ts >> secId >> courseId >> capacity >> start >> end;
        return new OpenEvent(ts, secId, courseId, capacity, start, end);
    }
    if (code == "X") {
        int ts; std::string secId;
        parts >> ts >> secId;
        return new CloseEvent(ts, secId);
    }
    if (code == "S") {
        int ts; std::string sid, fromSec, toSec;
        parts >> ts >> sid >> fromSec >> toSec;
        return new SwapEvent(ts, sid, fromSec, toSec);
    }
    throw std::runtime_error("unknown event code: " + code);
}

void readInput(const std::string& path, Simulator& simulator) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("cannot open the file");

    std::vector<std::string> lines;
    std::string raw;
    while (std::getline(file, raw)) {
        std::size_t comment = raw.find('#');          // '#' starts a comment
        if (comment != std::string::npos) raw = raw.substr(0, comment);
        std::string line = trim(raw);
        if (!line.empty()) lines.push_back(line);
    }

    std::size_t position = 0;
    auto next = [&]() -> std::string {
        if (position >= lines.size()) throw std::runtime_error("the input file ended early");
        return lines[position++];
    };
    auto nextInt = [&]() -> int { return std::stoi(next()); };

    std::istringstream header(next());
    int courseCount = 0;
    int studentCount = 0;
    header >> courseCount >> studentCount;
    (void)courseCount;   // the ids come from the lines below, so only S is needed

    int prereqCount = nextInt();
    for (int i = 0; i < prereqCount; ++i) {
        std::istringstream line(next());
        std::string before, after;
        line >> before >> after;
        simulator.addPrerequisite(before, after);
    }

    int sectionCount = nextInt();
    for (int i = 0; i < sectionCount; ++i) {
        std::istringstream line(next());
        std::string secId, courseId;
        int capacity, start, end;
        line >> secId >> courseId >> capacity >> start >> end;
        simulator.addSection(secId, courseId, capacity, start, end);
    }

    for (int i = 0; i < studentCount; ++i) {
        std::istringstream line(next());
        std::string sid, level;
        double gpa;
        int maxCredits, completedCount;
        line >> sid >> level >> gpa >> maxCredits >> completedCount;
        std::vector<std::string> completed;
        for (int k = 0; k < completedCount; ++k) {
            std::string cid;
            line >> cid;
            completed.push_back(cid);
        }
        simulator.addStudent(sid, level, gpa, maxCredits, completed);
    }

    int eventCount = nextInt();
    for (int i = 0; i < eventCount; ++i) {
        simulator.schedule(readEvent(next()));
    }
}

// ---------------------------------------------------------------------------
// The aggregate statistics required at the end of the output file.
// ---------------------------------------------------------------------------

std::vector<std::string> summaryLines(const Simulator& simulator) {
    const Stats& stats = simulator.stats();
    std::vector<std::string> lines;
    lines.push_back("=== SUMMARY ===");
    lines.push_back("Enroll requests: " + std::to_string(stats.enrollRequests) +
                    "  (OK " + std::to_string(stats.accepted) +
                    ", Waitlisted " + std::to_string(stats.waitlisted) +
                    ", Rejected " + std::to_string(stats.rejected) + ")");

    if (!stats.waitTimes.empty()) {
        int total = 0;
        for (int waited : stats.waitTimes) total += waited;
        double average = static_cast<double>(total) / static_cast<double>(stats.waitTimes.size());
        lines.push_back("Waitlist: " + std::to_string(stats.promotions) +
                        " promotion(s), average time-to-enroll " + oneDecimal(average) +
                        " timesteps");
    } else {
        lines.push_back("Waitlist: " + std::to_string(stats.promotions) +
                        " promotion(s), no waitlisted student was enrolled");
    }

    lines.push_back("Section utilization:");
    for (const auto& entry : simulator.sections()) {
        const Section& section = entry.second;
        int used = static_cast<int>(section.roster().size());
        double percent = section.capacity() > 0
                             ? static_cast<double>(used) / section.capacity() * 100.0
                             : 0.0;
        lines.push_back("  " + section.secId() + " " + section.courseId() + ": " +
                        std::to_string(used) + "/" + std::to_string(section.capacity()) + " (" +
                        oneDecimal(percent) + "%)");
    }

    lines.push_back("Acceptance rate by student level (accepted at request time):");
    for (const char* level : LEVEL_ORDER) {
        auto it = stats.byLevel.find(level);
        if (it == stats.byLevel.end()) continue;
        int requests = it->second.first;
        int accepted = it->second.second;
        double percent = requests > 0 ? static_cast<double>(accepted) / requests * 100.0 : 0.0;
        lines.push_back(std::string("  ") + level + ": " + std::to_string(requests) +
                        " request(s), " + std::to_string(accepted) + " accepted (" +
                        oneDecimal(percent) + "%)");
    }

    lines.push_back("Conflicts prevented: time " + std::to_string(stats.conflicts.at("Conflict")) +
                    ", prerequisite " + std::to_string(stats.conflicts.at("Prereq")) +
                    ", credits " + std::to_string(stats.conflicts.at("Credits")) +
                    ", duplicate " + std::to_string(stats.conflicts.at("Duplicate")));
    lines.push_back("Swaps: " + std::to_string(stats.swapRequests) + " request(s), " +
                    std::to_string(stats.swapsDone) + " completed");
    return lines;
}

// ---------------------------------------------------------------------------
// Interactive mode: one snapshot per timestep, then wait for Enter.
// ---------------------------------------------------------------------------

void showSnapshot(const Simulator& simulator) {
    std::cout << "\n";
    std::cout << "===== TIMESTEP " << simulator.clock() << " =====\n";

    std::cout << "Processed this timestep:\n";
    for (const std::string& line : simulator.linesThisStep()) std::cout << "  " << line << "\n";

    std::cout << "Upcoming events:\n";
    std::vector<Event*> upcoming = simulator.upcomingEvents();
    if (upcoming.empty()) {
        std::cout << "  none\n";
    } else {
        for (std::size_t i = 0; i < upcoming.size() && i < UPCOMING_EVENTS_SHOWN; ++i) {
            std::cout << "  " << upcoming[i]->ts() << " " << upcoming[i]->describe() << "\n";
        }
    }

    std::cout << "Sections:\n";
    for (const auto& entry : simulator.sections()) {
        const Section& section = entry.second;
        const WaitlistEntry* head = section.waitlistHead();
        std::string headText = head ? head->sid() + " (" + head->level() + ")" : "empty";
        std::cout << "  " << section.secId() << " " << section.courseId() << ": "
                  << section.roster().size() << "/" << section.capacity()
                  << " seats, waitlist head " << headText
                  << (section.isOpen() ? "" : "  [closed]") << "\n";
    }

    std::cout << "Students:\n";
    for (const auto& entry : simulator.students()) {
        const Student& student = entry.second;
        std::cout << "  " << student.sid() << " " << student.level() << ": " << student.credits()
                  << "/" << student.maxCredits() << " credits, " << student.enrolled().size()
                  << " section(s)\n";
    }

    std::cout << "Promotions this timestep: ";
    if (simulator.promotionsThisStep().empty()) {
        std::cout << "none\n";
    } else {
        const std::vector<std::string>& promotions = simulator.promotionsThisStep();
        for (std::size_t i = 0; i < promotions.size(); ++i) {
            if (i > 0) std::cout << ", ";
            std::cout << promotions[i];
        }
        std::cout << "\n";
    }
}

void runInteractive(Simulator& simulator) {
    while (simulator.runStep()) {
        showSnapshot(simulator);
        std::cout << "Press Enter for the next timestep, or q to stop: " << std::flush;
        std::string answer;
        if (!std::getline(std::cin, answer)) {     // end of input, for example a piped file
            std::cout << "\n";
            return;
        }
        std::string command = trim(answer);
        if (command == "q" || command == "Q") {
            std::cout << "Stopped early. The output file holds everything that ran.\n";
            return;
        }
    }
}

void printUsage() {
    std::cout << "usage: enrollment <input file> [--interactive] [--output <file>]\n"
              << "\n"
              << "  <input file>   input file to simulate, for example sample_input.txt\n"
              << "  --interactive  show a snapshot of every timestep and wait for Enter\n"
              << "  --output FILE  where to write the audit log and the summary "
                 "(default: output.txt)\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::string inputPath;
    std::string outputPath = "output.txt";
    bool interactive = false;

    for (int i = 1; i < argc; ++i) {
        std::string argument = argv[i];
        if (argument == "--interactive") {
            interactive = true;
        } else if (argument == "--output") {
            if (i + 1 >= argc) {
                std::cerr << "error: --output needs a file name\n";
                return 1;
            }
            outputPath = argv[++i];
        } else if (argument == "--help" || argument == "-h") {
            printUsage();
            return 0;
        } else if (!argument.empty() && argument[0] == '-') {
            std::cerr << "error: unknown option " << argument << "\n";
            printUsage();
            return 1;
        } else {
            inputPath = argument;
        }
    }

    if (inputPath.empty()) {
        printUsage();
        return 1;
    }

    Simulator simulator;
    try {
        readInput(inputPath, simulator);
    } catch (const std::exception& error) {
        std::cerr << "error: could not read " << inputPath << ": " << error.what() << "\n";
        return 1;
    }

    if (interactive) {
        runInteractive(simulator);
    } else {
        simulator.run();
    }

    std::vector<std::string> summary = summaryLines(simulator);
    std::vector<std::string> fileLines = simulator.logLines();
    fileLines.push_back("");
    fileLines.insert(fileLines.end(), summary.begin(), summary.end());

    std::ofstream out(outputPath);
    if (!out) {
        std::cerr << "error: could not write " << outputPath << "\n";
        return 1;
    }
    for (const std::string& line : fileLines) out << line << "\n";

    for (const std::string& line : summary) std::cout << line << "\n";
    std::cout << "\nFull log written to " << outputPath << "\n";
    return 0;
}
