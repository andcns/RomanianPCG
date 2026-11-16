"""Run an existing disposable PIE validator and exit its test editor cleanly.
UnrealEditor-Cmd <uproject> /Game/TopDown/Lvl_TopDown -unattended -nullrhi
-nosound -ExecutePythonScript=<this file> -BoardValidator=inventory
Allowed validators: inventory, graveyard_transition, travel_equipment.
No map, Blueprint, texture or project setting is saved.
"""
import re
from pathlib import Path
import unreal as u

match=re.search(r'-BoardValidator=(inventory|graveyard_transition|travel_equipment)(?:\s|$)',u.SystemLibrary.get_command_line())
assert match,'Specify -BoardValidator=inventory|graveyard_transition|travel_equipment'
name=match[1]
source=Path(__file__).with_name('validate_'+name+'.py')
namespace={'__file__':str(source),'QUIT_TEST_EDITOR':True}
exec(compile(source.read_text(encoding='utf-8-sig'),str(source),'exec'),namespace)
if name=='inventory':
 original_finish=namespace['finish']
 def finish(error=None):
  original_finish(error)
  def shutdown(_):
   if namespace['levels'].is_in_play_in_editor():return
   u.unregister_slate_post_tick_callback(shutdown_handle)
   u.SystemLibrary.quit_editor()
  shutdown_handle=u.register_slate_post_tick_callback(shutdown)
 namespace['finish']=finish
