import sys,unreal as u
from pathlib import Path
root=str(Path(__file__).resolve().parent)
sys.path.insert(0,root)
# Import only this task's authoring modules, even if previous tools cached names.
for name in ('author','layout','heightfield','road_warp','drape_heightfield','large_scatter_layout','grass_layout','packed_scatter','yard_stone_court','route_network'):
 sys.modules.pop(name,None)
import author
author.start()
