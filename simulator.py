"""The simulation engine: one clock, one event queue, and the enrollment rules."""

from data_structures import PrerequisiteGraph, PriorityQueue
from models import Course, Section, Student, WaitlistEntry


class Stats:
    """Every counter the aggregate summary needs."""

    def __init__(self):
        self.enroll_requests = 0
        self.accepted = 0
        self.waitlisted = 0
        self.rejected = 0
        self.promotions = 0
        self.wait_times = []            # timesteps spent waiting, one per promotion
        self.swap_requests = 0
        self.swaps_done = 0
        self.conflicts = {"Prereq": 0, "Conflict": 0, "Credits": 0, "Duplicate": 0}
        self.by_level = {}              # level -> [requests, accepted]

    def level_row(self, level):
        return self.by_level.setdefault(level, [0, 0])


class Simulator:
    """Holds the whole world and moves it forward one timestep at a time."""

    def __init__(self):
        self.clock = 0
        self.events = PriorityQueue()
        self.students = {}
        self.courses = {}
        self.sections = {}
        self.prereqs = PrerequisiteGraph()
        self.log_lines = []
        self.stats = Stats()
        self.lines_this_step = []       # what the console shows for one timestep
        self.promotions_this_step = []

    # ---------------------------------------------------------------- setup

    def add_course(self, cid):
        if cid not in self.courses:
            self.courses[cid] = Course(cid)
        return self.courses[cid]

    def add_prerequisite(self, before, after):
        self.add_course(before)
        self.add_course(after)
        self.prereqs.add_edge(before, after)

    def add_section(self, sec_id, course_id, capacity, start, end):
        self.add_course(course_id)
        section = Section(sec_id, course_id, capacity, start, end)
        self.sections[sec_id] = section
        self.courses[course_id].sections.append(section)
        return section

    def add_student(self, sid, level, gpa, max_credits, completed):
        for cid in completed:
            self.add_course(cid)
        self.students[sid] = Student(sid, level, gpa, max_credits, completed)

    def schedule(self, event):
        self.events.push(event.ts, event)

    # ----------------------------------------------------------- the clock

    def run(self):
        """Silent mode: run to the end, no console output."""
        while self.run_step() is not None:
            pass

    def run_step(self):
        """Process every event due at the next timestep, then stop.

        Returns the timestep that was processed, or None when the queue is
        empty. Interactive mode calls this once per snapshot; run() calls it in
        a loop.
        """
        if self.events.is_empty():
            return None
        self.clock = self.events.peek().ts
        self.lines_this_step = []
        self.promotions_this_step = []
        while not self.events.is_empty() and self.events.peek().ts == self.clock:
            event = self.events.pop()
            event.execute(self)
        return self.clock

    # ------------------------------------------------------------- logging

    def record(self, action, sid, sec_id, result, reason=None):
        """One line of the audit log: TS Action SID SecID Result [Reason]."""
        line = "{} {} {} {} {}".format(self.clock, action, sid, sec_id, result)
        if reason:
            line += " " + reason
        self.log_lines.append(line)
        self.lines_this_step.append(line)
        return line

    # ------------------------------------------------------------- requests

    def enroll(self, sid, sec_id):
        """E: check the four constraints in order, then seat or waitlist."""
        student = self.students.get(sid)
        section = self.sections.get(sec_id)
        self.stats.enroll_requests += 1
        row = self.stats.level_row(student.level) if student else None
        if row:
            row[0] += 1

        if student is None or section is None:
            self.stats.rejected += 1
            self.record("Enroll", sid, sec_id, "Rejected",
                        "UnknownStudent" if student is None else "UnknownSection")
            return
        if not section.is_open:
            self._reject("Enroll", student, sec_id, "Closed")
            return
        if student.is_enrolled_in(sec_id):
            self._reject("Enroll", student, sec_id, "Duplicate")
            return

        reason = self._check(student, section)
        if reason:
            self._reject("Enroll", student, sec_id, reason)
            return

        if section.is_full():
            section.add_to_waitlist(
                WaitlistEntry(student.sid, student.level, student.gpa, self.clock))
            self.stats.waitlisted += 1
            self.record("Enroll", sid, sec_id, "Waitlisted")
            return

        self._seat(student, section)
        self.stats.accepted += 1
        if row:
            row[1] += 1
        self.record("Enroll", sid, sec_id, "OK")

    def drop(self, sid, sec_id):
        """D: give the seat back, then let the waitlist move up at once."""
        student = self.students.get(sid)
        section = self.sections.get(sec_id)
        if student is None or section is None or not student.is_enrolled_in(sec_id):
            self.record("Drop", sid, sec_id, "Rejected", "NotEnrolled")
            return
        self._unseat(student, section)
        self.record("Drop", sid, sec_id, "OK")
        self._promote_from(section)

    def open_section(self, sec_id, course_id, capacity, start, end):
        """O: a new section is offered for a course."""
        if sec_id in self.sections:
            self.record("Open", "-", sec_id, "Rejected", "DuplicateSection")
            return
        section = self.add_section(sec_id, course_id, capacity, start, end)
        self.record("Open", "-", sec_id, "OK")
        # A new section is new capacity for that course, so students already
        # waiting for the course get the first chance at the new seats.
        others = [s for s in self.courses[course_id].sections
                  if s is not section and s.is_open]
        self._promote_from(section, sources=others)

    def close_section(self, sec_id):
        """X: cancel a section, drop everyone enrolled, clear its waitlist."""
        section = self.sections.get(sec_id)
        if section is None:
            self.record("Close", "-", sec_id, "Rejected", "UnknownSection")
            return
        section.is_open = False
        self.record("Close", "-", sec_id, "OK")
        for sid in sorted(section.roster):
            self._unseat(self.students[sid], section)
            self.record("Drop", sid, sec_id, "OK", "SectionClosed")
        section.roster.clear()
        for entry in section.waitlist.sorted_items():
            self.record("Cancel", entry.sid, sec_id, "OK", "SectionClosed")
        section.clear_waitlist()

    def swap(self, sid, from_sec, to_sec):
        """S: all or nothing. The source is released only inside the check."""
        self.stats.swap_requests += 1
        student = self.students.get(sid)
        source = self.sections.get(from_sec)
        target = self.sections.get(to_sec)
        label = "{}->{}".format(from_sec, to_sec)

        if student is None or source is None or target is None:
            self.record("Swap", sid, label, "Rejected", "Unknown")
            return
        if not student.is_enrolled_in(from_sec):
            self.record("Swap", sid, label, "Rejected", "NotEnrolled")
            return
        if not target.is_open:
            self.record("Swap", sid, label, "Rejected", "Closed")
            return

        # Release the source for the length of the check, then either finish the
        # swap or put the student back exactly where they were. Nothing else can
        # run in between, so the pair of moves stays atomic.
        self._unseat(student, source)
        reason = self._check(student, target)
        if reason is None and target.is_full():
            reason = "Capacity"
        if reason:
            self._seat(student, source)
            if reason in self.stats.conflicts:
                self.stats.conflicts[reason] += 1
            self.record("Swap", sid, label, "Rejected", reason)
            return

        self._seat(student, target)
        self.stats.swaps_done += 1
        self.record("Swap", sid, label, "OK")
        self._promote_from(source)

    # --------------------------------------------------------------- rules

    def _check(self, student, section):
        """None when the student may take this section, otherwise the reason.

        The order is the one the brief fixes: prerequisites, then timetable,
        then credit limit. Duplicate sections of one course come after those,
        and seat capacity is checked by the caller.
        """
        if not self.prereqs.is_satisfied(section.course_id, student.completed):
            return "Prereq"
        if student.has_time_conflict(section.start, section.end):
            return "Conflict"
        if student.credits() + self.courses[section.course_id].credits > student.max_credits:
            return "Credits"
        if self._in_another_section_of_course(student, section.course_id):
            return "Duplicate"
        return None

    def _in_another_section_of_course(self, student, course_id):
        for sec_id in student.enrolled:
            if self.sections[sec_id].course_id == course_id:
                return True
        return False

    def _seat(self, student, section):
        student.enroll(section.sec_id, section.start, section.end)
        section.roster.add(student.sid)

    def _unseat(self, student, section):
        student.drop(section.sec_id)
        section.roster.discard(student.sid)

    def _reject(self, action, student, sec_id, reason):
        self.stats.rejected += 1
        if reason in self.stats.conflicts:
            self.stats.conflicts[reason] += 1
        self.record(action, student.sid, sec_id, "Rejected", reason)

    def _promote_from(self, section, sources=None):
        """Fill free seats, best candidate first.

        `sources` defaults to the section's own waitlist. When a new section is
        opened the sources are the other sections of the same course, because
        those students are waiting for the course, not for one room.
        """
        if not section.is_open:
            return
        for source in (sources if sources is not None else [section]):
            while not section.is_full() and not source.waitlist.is_empty():
                entry = source.waitlist.pop()
                source.waiting.pop(entry.sid, None)
                student = self.students[entry.sid]
                reason = self._check(student, section)
                if reason:
                    # They cannot take the seat now, so the next candidate gets it.
                    if reason in self.stats.conflicts:
                        self.stats.conflicts[reason] += 1
                    self.record("Promote", entry.sid, section.sec_id, "Rejected", reason)
                    continue
                self._seat(student, section)
                self.stats.promotions += 1
                self.stats.wait_times.append(self.clock - entry.request_ts)
                self.record("Promote", entry.sid, section.sec_id, "OK")
                self.promotions_this_step.append("{} -> {}".format(entry.sid, section.sec_id))
