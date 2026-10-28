"""Compatibility entry point for the curved-river and terrain validation."""
from pathlib import Path
import runpy
runpy.run_path(str(Path(__file__).with_name('validate_terrain_river.py')), run_name='__main__')
