"""路徑設定。"""
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
COMMON = os.path.join(ROOT, 'common')
if COMMON not in sys.path:
    sys.path.insert(0, COMMON)
