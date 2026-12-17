#!/bin/bash
# Create the venv and build HiGHS. Needs g++ make curl python3-venv and network access.
set -e
cd "$(dirname "$0")"
if [ ! -d venv ]; then "${PYTHON:-python3}" -m venv venv; fi
venv/bin/python -m pip install --quiet -r requirements.txt
venv/bin/python -c "import openpyxl, sortedcontainers; print('Python environment ready: $PWD/venv')"
if [ ! -f highs_native/lib/libhighs.a ]; then ./build_highs.sh; fi
