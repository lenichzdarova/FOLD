from unittest import TestCase

from PartyChecks import check, check_arrival, check_floor, check_idle, round_trip


ORDER = """FOLD order AB:A:0 active=A rev=5 valid=1
FOLD turn A act=1 active=1 AP=7 HP=30
FOLD turn B act=0 active=0 AP=6 HP=30
FOLD control A camera=View atHero=1
FOLD watch cameras=1 consoles=1 observed=1 stale=0
FOLD member A 11111111111111111111111111111111 move=0
FOLD member B 22222222222222222222222222222222 move=0
"""


class PartyTraceTests(TestCase):
    def test_control_and_order(self):
        self.assertFalse(check(ORDER)[1])
        self.assertTrue(check(ORDER, require_split=True)[1])
        for old, new in (("stale=0", "stale=1"), ("observed=1", "observed=0"),
                         ("AB:A:0", "AA:A:0"), ("active=A", "active=B"), ("2222", "1111"),
                         ("control A", "control B"), ("act=0 active=0", "act=0 active=1"),
                         ("act=0 active=0", "act=1 active=1"), ("act=0 active=0", "act=1 active=0")):
            with self.subTest(change=new):
                self.assertTrue(check(ORDER.replace(old, new))[1])

    def test_idle(self):
        sample = "FOLD march checks=7 moves=3 column=0\nFOLD member A addr V(X=0) move=0 dead=0 stranded=0\n"
        self.assertFalse(check_idle(sample + sample, [1]))
        self.assertTrue(check_idle(sample, [1]))
        for old, new in (("X=0", "X=2"), ("checks=7", "checks=8"), ("move=0", "move=1")):
            self.assertTrue(check_idle(sample + sample.replace(old, new), [1]))

    def test_arrival(self):
        sample = "FOLD march checks=7\nFOLD member B a V(X=-1.00, Y=2.00, Z=98.00) move=0 dead=0 stranded=0\n"
        goal = [["1", "B", "-2", "2", "98", "1"]]
        self.assertFalse(check_arrival(sample, goal))
        for field in ("X=-1", "Z=98", "move=0", "dead=0", "stranded=0", "member B"):
            self.assertTrue(check_arrival(sample.replace(field, field + "1"), goal))
        self.assertTrue(check_arrival("", goal))
        self.assertFalse(check_arrival(sample.replace("Y=2.00, ", ""), [["1", "B", "-1", "0", "98", "0"]]))

    def test_stalled_before_portal(self):
        # NJoin, samples 70 and 71. Idle counters alone missed this failure.
        sample = ("FOLD march checks=131 moves=43 column=0\n"
                  "FOLD member B addr V(X=440.03, Y=-156.92, Z=98.15) move=0 dead=0 stranded=0\n")
        goal = [["1", "B", "-660", "-60", "98", "1"]]
        self.assertFalse(check_idle(sample + sample, [1]))
        self.assertTrue(check_arrival(sample + sample, goal))
        arrived = sample.replace("440.03", "-660.05").replace("-156.92", "-60.02")
        self.assertFalse(check_arrival(arrived, goal))

    def test_floor(self):
        row = "FOLD member A a V(X=1, Z=338.15) move=0 dead=0 stranded=0\n"
        leader = "FOLD march checks=7\n" + row
        follower = row.replace("member A", "member B")
        sample = [["1", "AB", "338", "1"]]
        self.assertFalse(check_floor(leader + follower, sample))
        self.assertTrue(check_floor(leader, sample))
        self.assertTrue(check_floor(leader + follower.replace("338", "98"), sample))
        self.assertTrue(check_floor(leader + follower.replace("stranded=0", "stranded=1"), sample))

    def test_trip(self):
        def sample(level, minute):
            header = f"FOLD snapshot map=L_FOLD{level} minutes={minute} leader=A\n"
            members = "".join(f"FOLD snapshot party={key}\n" for key in "ABCDEF")
            return header + members + "FOLD snapshot owner=A item=Pistol amount=1 guid=ABC rounds=7 drawn=1\n"

        trip = sample("Settlement", 9) + sample("Depot", 39) + sample("Settlement", 69)
        self.assertFalse(round_trip(trip))
        for key in ("guid=ABC", "rounds=7", "owner=A", "drawn=1", "minutes=39", "party=F"):
            with self.subTest(field=key):
                self.assertTrue(round_trip(trip.replace(key, key + "1", 1)))
        self.assertTrue(round_trip(sample("Depot", 39)))
