"""Bounded editor-only cleanup. Preserves runtime graph pins, defaults and links.
Only the five explicitly listed Board/Weather Blueprints are saved; no Graveyard/bell assets.
Backs up original files, validates semantic signatures and reports every removal.
"""
import unreal as u,json,hashlib,collections,shutil,traceback
from pathlib import Path
B=u.BlueprintEditorLibrary;G=u.BlueprintGraphEditor;P=u.BlueprintGraphPinLibrary
root=Path(u.Paths.project_dir());out=root/'Saved/BoardValidation';backup=out/'BlueprintCleanupBackup';backup.mkdir(exist_ok=True)
paths=['/Game/RomanianPCG/Board/BPs/BP_BoardGenerator','/Game/RomanianPCG/Board/PCG/BP_BoardEnvironmentGenerator','/Game/RomanianPCG/Board/PCG/BP_BoardFences','/Game/RomanianPCG/Board/PCG/BP_BoardNaturalScatter','/Game/RomanianPCG/Weather/BP_LightingController']
layout_graphs={'PlaceSpacedStone','RenderSurfacePathHalf','PrepareTreePalette','ScatterMediumGroup','TryMediumCandidate','TryGrassCandidate','TryVergeCandidate','ApplyEnvironmentVisuals'}
report={'passed':False,'assets':[],'removed_nodes':[],'removed_variables':[],'categories':[],'layouts':[]}
def pins(node):
 return [{'name':str(P.get_pin_name(p)),'direction':str(P.get_pin_direction(p)),'value':P.get_pin_value(p),'links':sorted((P.get_owning_node(q).get_name(),str(P.get_pin_name(q))) for q in P.list_connected_pins(p))} for p in B.list_all_pins(node)]
def signature(bp,excluded):
 return {g.get_name():[{'name':n.get_name(),'class':n.get_class().get_name(),'title':B.get_node_title(n),'pins':pins(n)} for n in G.get_graph_editor(g).list_all_nodes() if n.get_name() not in excluded.get(g.get_name(),set())] for g in B.list_graphs(bp)}
def category(name,asset):
 if name=='OnBoardGenerated':return 'Board|Events'
 if 'LightingController' in asset:
  if name.endswith('Ref') or name=='boardBackdropMID':return 'Internal|Scene References'
  if 'Brightness' in name:return 'Board|Brightness'
  if 'Board' in name or name=='bUseBackdrop':return 'Board|Presets and Preview'
  if 'Preview' in name:return 'Environment|Preview'
  return 'Environment|Presets'
 if any(x in name for x in ['Generator','BoundBoard','Board Generator','NaturalScatter']):return 'Internal|Generator References'
 if name.startswith(('Generated','RebuildCount')):return 'Diagnostics|Counts'
 if 'Stream' in name or name.endswith('Seed'):return 'Internal|Random Streams'
 if any(x in name for x in ['Mesh','Radius','Threshold','TerrainPatchScale']) and not name.startswith(('TileObstacle','RiverTotal')):return 'Appearance|Terrain and Placement'
 if 'River' in name or name.startswith('Bank'):return 'Internal|River State'
 if 'Crop' in name:return 'Internal|Crop State'
 if 'Verge' in name:return 'Internal|Verge State'
 if 'Fence' in name or 'Post' in name:return 'Internal|Fence State'
 return 'Internal|Generation State'
def arrange(editor):
 nodes=list(editor.list_all_nodes());byname={n.get_name():n for n in nodes}
 outgoing={n.get_name():set() for n in nodes};parents={n.get_name():set() for n in nodes}
 for node in nodes:
  for pin in B.list_all_pins(node):
   if P.get_pin_direction(pin)!=u.EdGraphPinDirection.EGPD_OUTPUT:continue
   for other in P.list_connected_pins(pin):
    target=P.get_owning_node(other)
    if target and target.get_name() in byname and target!=node:
     outgoing[node.get_name()].add(target.get_name());parents[target.get_name()].add(node.get_name())
 # Stable Kahn ranks; cycle remnants retain order in later columns rather than rewiring flow.
 incoming={k:len(v) for k,v in parents.items()};rank={k:0 for k in byname};queue=sorted(k for k,v in incoming.items() if not v);done=[]
 while queue:
  key=queue.pop(0);done.append(key)
  for target in sorted(outgoing[key]):
   rank[target]=max(rank[target],rank[key]+1);incoming[target]-=1
   if not incoming[target]:queue.append(target);queue.sort()
 for key in sorted(set(byname)-set(done)):rank[key]=max(rank.values(),default=0)+1
 # Keep pure inputs beside their first consumer instead of stacking every Get at the entry.
 for key in reversed(done):
  if outgoing[key] and not any(str(P.get_pin_name(p)) in ['execute','then','exec','LoopBody','Completed'] for p in B.list_all_pins(byname[key])):
   rank[key]=max(rank[key],min(rank[t] for t in outgoing[key])-1)
 columns=collections.defaultdict(list)
 for key in byname:columns[rank[key]].append(byname[key])
 # The serial palette builder is long: fold into numbered rows with alternating flow.
 wrap=12 if editor.get_graph().get_name()=='PrepareTreePalette' else max(columns,default=0)+1
 heights={col:sum(max(150,80+max(len(B.list_input_pins(n)),len(B.list_output_pins(n)))*30)+100 for n in items) for col,items in columns.items()}
 band_y={};top=0
 for band in range(max(columns,default=0)//wrap+1):
  band_y[band]=top;top+=max((h for col,h in heights.items() if col//wrap==band),default=0)+280
 for col,items in sorted(columns.items()):
  band=col//wrap;slot=col%wrap;slot=wrap-1-slot if band%2 else slot;y=band_y[band]
  for node in sorted(items,key=lambda n:(B.get_node_pos(n).y,n.get_name())):
   pin_count=max(len(B.list_input_pins(node)),len(B.list_output_pins(node)))
   B.set_node_pos(node,u.IntPoint(slot*560,y));y+=max(150,80+pin_count*30)+100
 if max(columns,default=0)>=wrap:
  for band,top in band_y.items():
   editor.add_comment_node('Palette steps '+str(band*wrap+1)+'–'+str(min((band+1)*wrap,max(columns)+1))+('  →' if band%2==0 else '  ←'),u.Vector2D(-80,top-130),u.Vector2D(1800,100))
 return {'nodes':len(nodes),'columns':len(columns),'width':min(max(columns,default=0)+1,wrap)*560,'unique_positions':len({(B.get_node_pos(n).x,B.get_node_pos(n).y) for n in nodes})}
try:
 all_blueprints=[a.get_asset() for a in u.AssetRegistryHelpers.get_asset_registry().get_assets_by_path('/Game',recursive=True) if str(a.asset_class_path.asset_name)=='Blueprint']
 for path in paths:
  bp=u.load_asset(path);disk=root/'Content'/Path(path.removeprefix('/Game/')+'.uasset');shutil.copy2(disk,backup/disk.name) if not (backup/disk.name).exists() else None
  excluded={};edits=0
  for graph in B.list_graphs(bp):
   editor=G.get_graph_editor(graph);dead=[]
   for node in editor.list_all_nodes():
    if node.get_class().get_name() not in ['K2Node_VariableGet','K2Node_CallFunction']:continue
    if all(not P.list_connected_pins(pin) for pin in B.list_all_pins(node)):
     dead.append(node);report['removed_nodes'].append({'asset':path,'graph':graph.get_name(),'node':node.get_name(),'title':B.get_node_title(node)})
   excluded[graph.get_name()]={n.get_name() for n in dead}
  expected=signature(bp,excluded)
  for graph in B.list_graphs(bp):
   editor=G.get_graph_editor(graph);editor.remove_nodes([n for n in editor.list_all_nodes() if n.get_name() in excluded[graph.get_name()]])
   if graph.get_name() in layout_graphs:
    comments=[B.get_comment_text(c) for c in editor.list_comment_nodes()]
    for comment in list(editor.list_comment_nodes()):editor.remove_comment_node(comment)
    stats=arrange(editor);stats.update({'asset':path,'graph':graph.get_name()});report['layouts'].append(stats)
    # One clear function header preserves old author notes; columns follow actual pin dependencies.
    text=graph.get_name()+': inputs on the left; follow data and execution to the right.'
    if comments:text+='\n'+'\n'.join(comments)
    editor.add_comment_node(text,u.Vector2D(-80,-210),u.Vector2D(min(stats['width'],1800),150));edits+=1
  for variable in B.list_member_variable_names(bp,False):
   if variable in ['TreeScatterStream_0','TreeMeshFootprintRadius_0']:
    # Exact duplicate members have no graph uses anywhere and no Source/Config/Tools references.
    for other in all_blueprints:
     for graph in B.list_graphs(other):
      assert not any(variable in [str(P.get_pin_name(p)) for p in B.list_all_pins(n)] for n in G.get_graph_editor(graph).list_all_nodes()),variable
    assert G.get_graph_editor(B.list_graphs(bp)[0]).remove_member_variable(variable)
    report['removed_variables'].append({'asset':path,'name':variable});edits+=1;continue
   if str(B.get_blueprint_variable_category(bp,variable)) in ['', 'Default']:
    cat=category(variable,path);B.set_blueprint_variable_category(bp,variable,cat);report['categories'].append({'asset':path,'name':variable,'category':cat});edits+=1
  assert signature(bp,{})==expected,('Runtime pin/default/link signature changed before compile',path)
  B.compile_blueprint(bp)
  errors=[B.get_node_title(n) for g in B.list_graphs(bp) for n in G.get_graph_editor(g).list_nodes_with_errors()]
  assert not errors,(path,errors)
  assert signature(bp,{})==expected,('Runtime pin/default/link signature changed after compile',path)
  assert u.EditorAssetLibrary.save_loaded_asset(bp,False),path
  report['assets'].append({'path':path,'runtime_signature_sha256':hashlib.sha256(json.dumps(expected,sort_keys=True).encode()).hexdigest(),'compile_errors':errors})
 report['passed']=True
except:report['error']=traceback.format_exc();u.log_error(report['error'])
(out/'blueprint-cleanup.json').write_text(json.dumps(report,indent=2))
u.SystemLibrary.quit_editor()
