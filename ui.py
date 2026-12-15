"""The interactive console and the aggregate summary."""

LEVELS = ["Senior", "Junior", "Sophomore", "Freshman"]


class UI:
    """One snapshot per timestep, then wait for the operator to press Enter."""

    def __init__(self, simulator, upcoming=5):
        self.sim = simulator
        self.upcoming = upcoming

    def run(self):
        while True:
            ts = self.sim.run_step()
            if ts is None:
                return
            self.show(ts)
            answer = input("Press Enter for the next timestep, or q to stop: ").strip().lower()
            if answer == "q":
                print("Stopped early. The output file holds everything that ran.")
                return

    def show(self, ts):
        sim = self.sim
        print("")
        print("===== TIMESTEP {} =====".format(ts))

        print("Processed this timestep:")
        for line in sim.lines_this_step:
            print("  " + line)

        print("Upcoming events:")
        upcoming = sim.events.sorted_items()[:self.upcoming]
        if upcoming:
            for event in upcoming:
                print("  {} {}".format(event.ts, event.describe()))
        else:
            print("  none")

        print("Sections:")
        for sec_id in sorted(sim.sections):
            section = sim.sections[sec_id]
            head = section.waitlist_head()
            head_text = "{} ({})".format(head.sid, head.level) if head else "empty"
            state = "" if section.is_open else "  [closed]"
            print("  {} {}: {}/{} seats, waitlist head {}{}".format(
                sec_id, section.course_id, len(section.roster),
                section.capacity, head_text, state))

        print("Students:")
        for sid in sorted(sim.students):
            student = sim.students[sid]
            print("  {} {}: {}/{} credits, {} section(s)".format(
                sid, student.level, student.credits(),
                student.max_credits, len(student.enrolled)))

        promotions = sim.promotions_this_step
        print("Promotions this timestep: " + (", ".join(promotions) if promotions else "none"))


def summary_lines(simulator):
    """The aggregate statistics required at the end of the output file."""
    stats = simulator.stats
    lines = ["=== SUMMARY ==="]
    lines.append("Enroll requests: {}  (OK {}, Waitlisted {}, Rejected {})".format(
        stats.enroll_requests, stats.accepted, stats.waitlisted, stats.rejected))

    if stats.wait_times:
        average = sum(stats.wait_times) / len(stats.wait_times)
        lines.append("Waitlist: {} promotion(s), average time-to-enroll {:.1f} timesteps".format(
            stats.promotions, average))
    else:
        lines.append("Waitlist: {} promotion(s), no waitlisted student was enrolled".format(
            stats.promotions))

    lines.append("Section utilization:")
    for sec_id in sorted(simulator.sections):
        section = simulator.sections[sec_id]
        used = len(section.roster)
        percent = (used / section.capacity * 100) if section.capacity else 0.0
        lines.append("  {} {}: {}/{} ({:.1f}%)".format(
            sec_id, section.course_id, used, section.capacity, percent))

    lines.append("Acceptance rate by student level (accepted at request time):")
    for level in LEVELS:
        if level in stats.by_level:
            requests, accepted = stats.by_level[level]
            percent = (accepted / requests * 100) if requests else 0.0
            lines.append("  {}: {} request(s), {} accepted ({:.1f}%)".format(
                level, requests, accepted, percent))

    conflicts = stats.conflicts
    lines.append("Conflicts prevented: time {}, prerequisite {}, credits {}, duplicate {}".format(
        conflicts["Conflict"], conflicts["Prereq"], conflicts["Credits"], conflicts["Duplicate"]))
    lines.append("Swaps: {} request(s), {} completed".format(
        stats.swap_requests, stats.swaps_done))
    return lines
