"""The event objects.

Every event carries the timestep it is due at, and an execute() that the
simulator calls when the clock reaches that timestep. The event itself holds no
rules: it just hands the request to the simulator.
"""


class Event:
    """Base class for the five request types."""

    def __init__(self, ts):
        self.ts = ts

    def execute(self, simulator):
        raise NotImplementedError("each event type implements execute()")

    def describe(self):
        return "event"


class EnrollEvent(Event):
    """E TS SID SecID - a student asks for a seat."""

    def __init__(self, ts, sid, sec_id):
        super().__init__(ts)
        self.sid = sid
        self.sec_id = sec_id

    def execute(self, simulator):
        simulator.enroll(self.sid, self.sec_id)

    def describe(self):
        return "Enroll {} {}".format(self.sid, self.sec_id)


class DropEvent(Event):
    """D TS SID SecID - a student gives a seat back."""

    def __init__(self, ts, sid, sec_id):
        super().__init__(ts)
        self.sid = sid
        self.sec_id = sec_id

    def execute(self, simulator):
        simulator.drop(self.sid, self.sec_id)

    def describe(self):
        return "Drop {} {}".format(self.sid, self.sec_id)


class OpenEvent(Event):
    """O TS SecID CID Capacity Start End - a new section is offered."""

    def __init__(self, ts, sec_id, course_id, capacity, start, end):
        super().__init__(ts)
        self.sec_id = sec_id
        self.course_id = course_id
        self.capacity = capacity
        self.start = start
        self.end = end

    def execute(self, simulator):
        simulator.open_section(self.sec_id, self.course_id, self.capacity, self.start, self.end)

    def describe(self):
        return "Open {} {} ({} seats)".format(self.sec_id, self.course_id, self.capacity)


class CloseEvent(Event):
    """X TS SecID - a section is cancelled."""

    def __init__(self, ts, sec_id):
        super().__init__(ts)
        self.sec_id = sec_id

    def execute(self, simulator):
        simulator.close_section(self.sec_id)

    def describe(self):
        return "Close {}".format(self.sec_id)


class SwapEvent(Event):
    """S TS SID SecID_from SecID_to - move to another section, all or nothing."""

    def __init__(self, ts, sid, from_sec, to_sec):
        super().__init__(ts)
        self.sid = sid
        self.from_sec = from_sec
        self.to_sec = to_sec

    def execute(self, simulator):
        simulator.swap(self.sid, self.from_sec, self.to_sec)

    def describe(self):
        return "Swap {} {} -> {}".format(self.sid, self.from_sec, self.to_sec)
