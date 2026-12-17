"""Times in minutes, distances in km. TT is filled by ga_instances.build()."""
from dataclasses import dataclass

D = 0             # depot
TT = [[0]]        # travel time
MAXDUTY = 540     # only used for reporting


@dataclass
class Trip:
    id: int
    start: int
    end: int
    sloc: int
    eloc: int
    dist: int
