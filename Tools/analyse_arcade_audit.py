"""Summarise the native gameplay audits and recreate tutorial-candidate metadata.
Run after RomanianPCG.Arcade.Audit with -ArcadeAuditLabel=release and
-ArcadeAuditLabel=legacy-final -ArcadeLegacyAudit. Uses only the Python standard library.
"""
import json,statistics,collections,argparse,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SAVED=ROOT/'RomanianPCG/Saved/BoardValidation'
def distribution(values):
 values=sorted(values)
 return {'min':values[0],'median':statistics.median(values),'mean':statistics.mean(values),'p90':values[min(len(values)-1,int(len(values)*.9))],'max':values[-1]}
def summarise(data):
 rows=[r for r in data['rows'] if r['certified']];bands=[];failures=[]
 for i in range(3):
  b=[r['bands'][i] for r in rows];counts=[sum(x['weather_departures'][j] for x in b) for j in range(3)]
  nodes=sum(x['nodes'] for x in b);steps=sum(x['travel_steps'] for x in b)
  bands.append({'nodes':nodes,'terrain_mean_ordinal':sum(x['terrain_sum'] for x in b)/nodes,
   'villagers':sum(x['villagers'] for x in b),'paid_villagers':sum(x['paid'] for x in b),
   'folklore_nodes':sum(x['folklore_nodes'] for x in b),
   'travel_time_per_step':sum(x['travel_time'] for x in b)/steps,'food_per_step':sum(x['travel_food'] for x in b)/steps,
   'weather_departures':counts,'weather_percent':[round(100*c/sum(counts),3) for c in counts]})
 min_free_counts=[];first_free_worst=[];free_before_middle=[]
 for r in rows:
  nodes={n['id']:n for n in r['nodes']};order=sorted(nodes,key=lambda i:nodes[i]['progress'])
  minimum={r['start']:0};minimum_early={r['start']:0};depth={r['start']:0};worst_first={r['start']:0}
  for i in order:
   if i not in minimum:continue
   n=nodes[i];free=n['role']==2 and n['price']==0
   count=minimum[i]+int(free);early=minimum_early[i]+int(free and n['progress']<1/3)
   worst=worst_first[i] if worst_first[i] else depth[i] if free else 0
   for j in n['links']:
    minimum[j]=min(minimum.get(j,10**9),count);minimum_early[j]=min(minimum_early.get(j,10**9),early)
    depth[j]=max(depth.get(j,0),depth[i]+1)
    # Worst first lesson across branches; zero means a branch still has no lesson.
    if j not in worst_first:worst_first[j]=worst
    elif not worst or not worst_first[j]:worst_first[j]=0
    else:worst_first[j]=max(worst_first[j],worst)
  min_free_counts.append(minimum.get(r['finish'],0));free_before_middle.append(minimum_early.get(r['finish'],0))
  first_free_worst.append(worst_first.get(r['finish'],0))
  for f in r.get('static_equipment_failures',[]):failures.append({'seed':r['seed'],**f})
 out={k:data[k] for k in ['seeds','certified','replay_failures','greedy_wins','random_wins_of_4_per_seed','starting_configurations','finishable_configurations']}
 out['finishable_percent']=100*data['certified']/data['seeds'];out['visible_cost_policy_win_percent']=100*data['greedy_wins']/data['seeds']
 out['random_route_policy_win_percent']=100*data['random_wins_of_4_per_seed']/(4*data['seeds'])
 out['failure_reasons']=dict(collections.Counter(r['failure'] for r in data['rows'] if not r['certified']))
 out['fixed_equipment_failures']=failures
 for key in ['optimal_time','deadline','food_spent','slack','minimum_starting_food','max_graveyards_any_path','max_adverse_streak']:
  out[key]=distribution([r[key] for r in rows])
 out['bands']=bands;out['all_paths_contain_free_knowledge']=sum(c>0 for c in min_free_counts)
 out['all_paths_have_early_free_knowledge']=sum(c>0 for c in free_before_middle)
 out['all_layout_pairs_unique']=sum(r['unique_graveyard_layouts'] for r in rows)
 out['boards_with_different_route_lengths']=sum(r['longest_moves']>r['shortest_moves'] for r in rows)
 out['greedy_policy_recovery_acceptances']=sum(r['greedy_recovery_used'] for r in rows)
 out['repair_attempts']=dict(collections.Counter(r['terrain_attempt'] for r in rows))
 return out
def candidates(data):
 found=[]
 for r in data['rows']:
  if not r['certified'] or not r['greedy_win'] or r['random_wins_of_4']!=4 or r['finishable_starting_configs']!=7:continue
  ns={n['id']:n for n in r['nodes']};route=r['route'];early=[ns[i] for i in route if ns[i]['progress']<1/3];middle=[ns[i] for i in route if 1/3<=ns[i]['progress']<2/3]
  gs=[n for n in ns.values() if n['role']==1];visited=[n for n in gs if n['id'] in route]
  if len(route)<12 or len(gs)!=2 or len(visited)!=1:continue
  if not any(n['role']==2 and n['price']==0 for n in early) or not any(n['role']==2 and n['price']>0 for n in middle):continue
  if not 1/3<=visited[0]['progress']<2/3 or visited[0]['terrain']>2:continue
  optional=next(n for n in gs if n['id'] not in route)
  if optional['progress']<2/3:continue
  seen={visited[0]['id']};queue=list(seen)
  for i in queue:
   for j in ns[i]['links']:
    if j not in seen:seen.add(j);queue.append(j)
  if optional['id'] not in seen:continue
  costs=[b['travel_time']/max(1,b['travel_steps']) for b in r['bands']]
  if min(b['travel_steps'] for b in r['bands'])<2 or costs[0]>3 or costs[2]<costs[0]+1 or r['greedy_slack']<8 or r['minimum_starting_food']>42:continue
  score=r['greedy_slack']+r['slack']+3*(r['longest_moves']-r['shortest_moves'])-abs(len(route)-15)*2-costs[0]*2
  found.append((score,r))
 return [r for _,r in sorted(found,key=lambda pair:(-pair[0],pair[1]['seed']))[:5]]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--baseline',default='legacy-final');ap.add_argument('--final',default='release');args=ap.parse_args()
 before=json.loads((SAVED/f'arcade-{args.baseline}.json').read_text(encoding='utf-8-sig'))
 after=json.loads((SAVED/f'arcade-{args.final}.json').read_text(encoding='utf-8-sig'))
 summary={'baseline':summarise(before),'arcade':summarise(after)}
 assert summary['arcade']['certified']==summary['arcade']['seeds'],'A board was rejected; inspect failure reasons'
 assert summary['arcade']['replay_failures']==0
 assert summary['arcade']['max_graveyards_any_path']['max']<=2
 assert summary['arcade']['max_adverse_streak']['max']<=2
 assert summary['arcade']['all_layout_pairs_unique']==summary['arcade']['seeds']
 assert summary['arcade']['all_paths_contain_free_knowledge']==summary['arcade']['seeds']
 chosen=candidates(after);assert len(chosen)>=3
 (SAVED/'tutorial-candidates.json').write_text(json.dumps(chosen,indent=2),encoding='utf-8')
 summary['tutorial_candidates']=[{'seed':r['seed'],'certificate_time':r['optimal_time'],'deadline':r['deadline'],'minimum_starting_food':r['minimum_starting_food'],'greedy_time':r['greedy_time'],'greedy_slack':r['greedy_slack'],'route':r['route']} for r in chosen]
 summary['source_hashes']={name:hashlib.sha256((SAVED/name).read_bytes()).hexdigest() for name in [f'arcade-{args.baseline}.json',f'arcade-{args.final}.json']}
 (SAVED/'arcade-summary.json').write_text(json.dumps(summary,indent=2),encoding='utf-8')
 print(json.dumps({k:{f:summary[k][f] for f in ['seeds','certified','finishable_percent','visible_cost_policy_win_percent','random_route_policy_win_percent','all_paths_contain_free_knowledge','max_graveyards_any_path','max_adverse_streak']} for k in ['baseline','arcade']},indent=2))
if __name__=='__main__':main()
