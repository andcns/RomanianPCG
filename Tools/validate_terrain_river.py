"""Run in Unreal's editor world; restores the user's seed and controls."""
import unreal, math, re
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
scatter=next(a for a in actors if a.get_class().get_name()=='BP_BoardEnvironmentGenerator_C')
board=scatter.get_editor_property('Board Generator ')
seed=board.get_editor_property('GenerationSeed')
chance=scatter.get_editor_property('RiverCrossingChance')
enabled=scatter.get_editor_property('RiverEnabled')
def comps(a):return {c.get_name():c for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent)}
def snapshot(a):return {k:[c.get_instance_transform(i,True).export_text() for i in range(c.get_instance_count())] for k,c in comps(a).items()}
def verify():
 cs=comps(scatter);bc=comps(board);ids=list(scatter.get_editor_property('RiverTileIDs'));dirs=list(scatter.get_editor_property('RiverDirections'))
 grass=set(scatter.get_editor_property('GrassTileIDs'));dirt=set(scatter.get_editor_property('DirtTileIDs'))
 replacement=list(scatter.get_editor_property('SurfaceReplacementTileIDs'));roads=set(board.call_method('GetScatterTileIDs')[1]);bridge=scatter.get_editor_property('RiverBridgeTileID')
 assert not grass&dirt and not (grass|dirt)&(set(ids)|roads)
 assert set(replacement)==set(ids)|grass|dirt and len(replacement)==len(set(replacement))
 assert len(scatter.get_editor_property('HiddenRiverTileTransforms'))==len(replacement)
 assert cs['ISM_Grass'].get_instance_count()==len(grass) and cs['ISM_Dirt'].get_instance_count()==len(dirt)
 assert sum(cs[n].get_instance_count() for n in ['ISM_River','ISM_RiverCorner','ISM_RiverSharp'])==len(ids)
 assert cs['ISM_Bridges'].get_instance_count()==(3 if bridge>=0 else 0)
 w=board.get_editor_property('GridWidth');h=board.get_editor_property('GridHeight')
 tiles=board.call_method('GetBoardData')[1];positions=[]
 for t in tiles:
  m=re.search(r'WorldPosition_[^=]+=\(X=([^,]+),Y=([^,]+),Z=([^\)]+)\)',t.export_text());positions.append(tuple(map(float,m.groups())))
 scale=scatter.get_editor_property('TileInradius')/50
 for i in range(len(tiles)):
  tf=bc['ISM_HexTiles'].get_instance_transform(i,True)
  if i in replacement:assert tf.scale3d.x==0
  else:
   assert abs(tf.scale3d.x-tf.scale3d.z)<.001
   assert abs(tf.translation.z+20*tf.scale3d.z-positions[i][2]-20)<.001
 for name in ['ISM_River','ISM_RiverCorner','ISM_RiverSharp','ISM_Grass','ISM_Dirt']:
  c=cs[name]
  for i in range(c.get_instance_count()):
   tf=c.get_instance_transform(i,True)
   assert abs(tf.scale3d.x-scale)<.001 and abs(tf.scale3d.z-scale)<.001
   assert abs(tf.translation.z+20*scale-20)<.001
 if ids:
  assert len(ids)==len(dirs) and len(ids)==len(set(ids)) and len(ids)>=2
  steps=[(1,0),(0,1),(-1,1)]
  def inside(q,r):return 0<=q<w and 0<=r<h
  dq,dr=steps[scatter.get_editor_property('RiverAxis')]
  assert not inside(ids[0]%w-dq,ids[0]//w-dr)
  dq,dr=steps[dirs[-1]];assert not inside(ids[-1]%w+dq,ids[-1]//w+dr)
  for j,(a,b) in enumerate(zip(ids,ids[1:])):
   dq,dr=steps[dirs[j]];assert (a%w+dq,a//w+dr)==(b%w,b//w)
  assert set(ids)&roads==({bridge} if bridge>=0 else set())
  bends=sum(a!=b for a,b in zip([scatter.get_editor_property('RiverAxis')]+dirs,dirs))
  assert cs['ISM_RiverCorner'].get_instance_count()+cs['ISM_RiverSharp'].get_instance_count()==bends
  for i in range(len(tiles)):
   if i in roads or i in ids:continue
   distance=min(math.dist(positions[i][:2],positions[j][:2]) for j in ids)
   if distance<=scatter.get_editor_property('RiverGrassRadius')*scale*100:assert i in grass
 for name in ['ISM_Trees','ISM_Houses','ISM_Mansions','ISM_Towers']:
  c=cs[name]
  for i in range(c.get_instance_count()):
   p=c.get_instance_transform(i,True).translation
   nearest=min(range(len(tiles)),key=lambda j:math.dist((p.x,p.y),positions[j][:2]))
   assert nearest not in ids and nearest not in roads
 return len(ids),cs['ISM_RiverCorner'].get_instance_count()+cs['ISM_RiverSharp'].get_instance_count(),bridge,len(grass),len(dirt)
try:
 results=[]
 for s in [4,7,8,11,16,22,29,50,65,78,1111,12345]:
  board.set_editor_property('GenerationSeed',s);board.call_method('RegenerateBoard')
  result=verify();before=snapshot(scatter);boardbefore=snapshot(board)
  scatter.call_method('RebuildScatter');assert snapshot(scatter)==before and snapshot(board)==boardbefore,'determinism'
  scatter.call_method('ClearScatter')
  assert all(c.get_instance_count()==0 for c in comps(scatter).values())
  assert all(comps(board)['ISM_HexTiles'].get_instance_transform(i,True).scale3d.x>0 for i in range(64))
  scatter.call_method('RebuildScatter');assert snapshot(scatter)==before,'restore'
  results.append((s,result))
 assert any(r[1][1]>0 for r in results),'no curved rivers'
 assert any(r[1][2]>=0 for r in results) and any(r[1][2]<0 for r in results)
 assert any(r[1][4]>0 for r in results),'no dirt'
 scatter.set_editor_property('RiverEnabled',False);scatter.call_method('RebuildScatter');assert not list(scatter.get_editor_property('RiverTileIDs'));verify()
 print('TERRAIN_RIVER_VALIDATION_PASS',results)
finally:
 scatter.set_editor_property('RiverEnabled',enabled);scatter.set_editor_property('RiverCrossingChance',chance)
 board.set_editor_property('GenerationSeed',seed);board.call_method('RegenerateBoard')
