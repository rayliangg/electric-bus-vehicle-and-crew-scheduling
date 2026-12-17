#!/bin/bash
# Run all equivalence tests (Python results are cached in test/results/), 7 processes in parallel.
# The Python timings were measured with 7 processes running at once.
cd "$(dirname "$0")"
PY=$(cd ../.. && pwd)/environment/venv/bin/python
{
  # longest first
  for n in ga_800_full ga_400_full ga_200_full ga_800 ga_400 ga_200 ga_100; do echo "$n"; done
} | xargs -P 7 -L 1 bash -c 'mkdir -p results/logs; '"$PY"' compare.py --only $0 > results/logs/$0.log 2>&1; tail -2 results/logs/$0.log'
echo "=== summary"
cat results/logs/*.log | grep -E 'SAME|DIFF' | grep -v '^ALL'
grep -l 'SOME DIFFER\|Error\|failed' results/logs/*.log && echo "SOMETHING FAILED" || echo "ALL CASES SAME"
