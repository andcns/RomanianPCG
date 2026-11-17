"""Read-only project content, Blueprint graph and asset-reference audit. No assets saved.
Run in a disposable editor with -ExecutePythonScript=<this file>.
"""
import unreal as u,json,time,traceback,collections,hashlib
from pathlib import Path
started=time.perf_counter();root=Path(u.Paths.project_dir());out=root/'Saved/BoardValidation';out.mkdir(exist_ok=True)
B=u.BlueprintEditorLibrary;G=u.BlueprintGraphEditor;P=u.BlueprintGraphPinLibrary
registry=u.AssetRegistryHelpers.get_asset_registry();registry.search_all_assets(True)
assets=registry.get_assets_by_path('/Game',recursive=True)
report={'read_only':True,'classes':dict(collections.Counter(str(a.asset_class_path.asset_name) for a in assets)),'blueprints':[],'unreferenced_candidates':[],'redirectors':[],'large_assets':[],'errors':[]}
options=u.AssetRegistryDependencyOptions(include_soft_package_references=True,include_hard_package_references=True,include_searchable_names=True,include_soft_management_references=True,include_hard_management_references=True)
packages={str(a.package_name) for a in assets}
for a in assets:
 name=str(a.package_name);refs=[str(x) for x in registry.get_referencers(a.package_name,options) if str(x)!=name]
 if not refs:report['unreferenced_candidates'].append({'path':name,'class':str(a.asset_class_path.asset_name),'warning':'Not proof of dead content: maps, reflection, strings, editor authoring and future team work may use this.'})
 if str(a.asset_class_path.asset_name)=='ObjectRedirector':report['redirectors'].append(name)
for p in (root/'Content').rglob('*.uasset'):
 if p.stat().st_size>1024*1024:report['large_assets'].append({'path':str(p.relative_to(root)).replace('\\','/'),'bytes':p.stat().st_size})
for a in sorted(assets,key=lambda a:str(a.package_name)):
 if str(a.asset_class_path.asset_name) not in ['Blueprint','AnimBlueprint','ControlRigBlueprint']:continue
 name=str(a.package_name);entry={'path':name,'graphs':[],'variables':[]}
 try:
  bp=a.get_asset()
  for v in B.list_member_variable_names(bp,False):
   entry['variables'].append({'name':v,'category':str(B.get_blueprint_variable_category(bp,v))})
  cls=bp.generated_class();default=u.get_default_object(cls)
  if isinstance(default,u.Actor):
   tick=default.get_editor_property('primary_actor_tick')
   entry['tick']={'export':tick.export_text(),'interval':tick.get_editor_property('tick_interval')}
  for graph in B.list_graphs(bp):
   editor=G.get_graph_editor(graph);nodes=list(editor.list_all_nodes());nr=[];no_links=[];backwards=0;long_links=0;calls=[]
   for node in nodes:
    title=B.get_node_title(node);pos=B.get_node_pos(node);pins=[]
    for pin in B.list_all_pins(node):
     links=[P.get_owning_node(other) for other in P.list_connected_pins(pin)]
     pins.append({'name':str(P.get_pin_name(pin)),'direction':str(P.get_pin_direction(pin)),'value':P.get_pin_value(pin),'links':sorted(n.get_name() for n in links if n)})
     if 'EGPD_OUTPUT' in str(P.get_pin_direction(pin)):
      for n in links:
       if n:
        q=B.get_node_pos(n);backwards+=q.x<pos.x-100;long_links+=abs(q.x-pos.x)>2000 or abs(q.y-pos.y)>2000
    if not any(p['links'] for p in pins):no_links.append({'name':node.get_name(),'class':node.get_class().get_name(),'title':title})
    if any(x in title.lower() for x in ['all actors','all widgets','tick','print string','line trace','add instance','add instances','get component','for each']):calls.append(title)
    nr.append({'name':node.get_name(),'class':node.get_class().get_name(),'title':title,'x':pos.x,'y':pos.y,'pins':pins})
   comments=[{'text':B.get_comment_text(c)} for c in editor.list_comment_nodes()]
   entry['graphs'].append({'name':graph.get_name(),'nodes':nr,'comments':comments,'backward_wires':backwards,'long_wires':long_links,'disconnected':no_links,'hotspot_calls':calls,'compiler_errors':[B.get_node_title(n) for n in editor.list_nodes_with_errors()],'compiler_warnings':[B.get_node_title(n) for n in editor.list_nodes_with_warnings()]})
  report['blueprints'].append(entry)
 except:report['errors'].append({'path':name,'error':traceback.format_exc()});report['blueprints'].append(entry)
report['elapsed_seconds']=time.perf_counter()-started
report['large_assets'].sort(key=lambda a:-a['bytes'])
(out/'project-audit.json').write_text(json.dumps(report,indent=2))
u.log('Project audit completed: '+str(len(report['blueprints']))+' Blueprints, errors='+str(len(report['errors'])))
u.SystemLibrary.quit_editor()
