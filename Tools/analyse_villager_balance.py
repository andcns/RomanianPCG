"""Compare two native Arcade.Audit reports; assert production Villager placement contracts.

Run with --before/--after paths to arcade-*.json and --output to a summary JSON.
No Unreal assets or production settings are changed.
"""
import argparse
import collections
import hashlib
import json
import statistics
from pathlib import Path


def spread(values):
    return {'min': min(values), 'mean': round(statistics.mean(values), 4),
            'median': statistics.median(values), 'max': max(values)}


def band(node):
    return min(2, int(node['progress'] * 3))


def opening_knowledge(row):
    nodes = {n['id']: n for n in row['nodes']}
    minimum = {row['start']: 0}
    for n in sorted(nodes.values(), key=lambda n: (n['progress'], n['id'])):
        count = minimum[n['id']] + int(n['role'] == 2 and n['price'] == 0 and band(n) == 0)
        for nxt in n['links']:
            minimum[nxt] = min(minimum.get(nxt, 100000), count)
    return minimum[row['finish']] > 0


def summarise(data):
    rows = [r for r in data['rows'] if r['certified']]
    totals = [sum(n['role'] == 2 for n in r['nodes']) for r in rows]
    stages = []
    for stage in range(3):
        sets = [[n for n in r['nodes'] if band(n) == stage] for r in rows]
        villagers = [sum(n['role'] == 2 for n in ns) for ns in sets]
        travel = sum(n['role'] == 0 for ns in sets for n in ns)
        node_count = sum(map(len, sets))
        stages.append({'nodes': node_count, 'villagers_per_board': spread(villagers),
                       'villager_count_distribution': dict(sorted(collections.Counter(villagers).items())),
                       'travel_percent': round(100 * travel / node_count, 3)})
    return {'seeds': data['seeds'], 'certified': data['certified'],
            'certificate_replay_failures': data['replay_failures'],
            'failure_reasons': dict(collections.Counter(r['failure'] for r in data['rows'] if not r['certified'])),
            'villagers_per_board': spread(totals),
            'villagers_on_certified_route': spread([sum(n['role'] == 2 and n['id'] in r['route'] for n in r['nodes']) for r in rows]),
            'bands': stages, 'all_paths_have_early_free_knowledge': sum(map(opening_knowledge, rows)),
            'visible_cost_policy_wins': data['greedy_wins'],
            'visible_cost_policy_win_percent': round(100 * data['greedy_wins'] / data['seeds'], 3),
            'random_route_wins_of_4_per_seed': data['random_wins_of_4_per_seed'],
            'random_route_win_percent': round(100 * data['random_wins_of_4_per_seed'] / (4 * data['seeds']), 3),
            'fixed_starting_loadouts_finishable': data['finishable_configurations'],
            'fixed_starting_loadouts_tested': data['starting_configurations'],
            'fixed_loadout_failures': [{'seed': r['seed'], **f} for r in rows for f in r['static_equipment_failures']],
            'certificate_time': spread([r['optimal_time'] for r in rows]),
            'certificate_food_debit': spread([r['food_spent'] for r in rows]),
            'minimum_starting_food': spread([r['minimum_starting_food'] for r in rows]),
            'max_graveyards_any_path': max(r['max_graveyards_any_path'] for r in rows),
            'unique_graveyard_layouts': sum(r['unique_graveyard_layouts'] for r in rows),
            'max_adverse_weather_streak': max(r['max_adverse_streak'] for r in rows),
            'boards_with_different_route_lengths': sum(r['shortest_moves'] != r['longest_moves'] for r in rows),
            'terrain_assignment_attempts': dict(collections.Counter(r['terrain_attempt'] for r in rows))}


def validate(before, after):
    assert before['seeds'] == after['seeds']
    assert after['certified'] == after['seeds'] and after['replay_failures'] == 0
    prior = {r['seed']: r for r in before['rows']}
    changed = collections.Counter()
    for r in after['rows']:
        old = prior[r['seed']]
        old_nodes = {n['id']: n for n in old['nodes']}
        assert (r['start'], r['finish']) == (old['start'], old['finish'])
        assert len(r['nodes']) == len(old_nodes)
        for n in r['nodes']:
            p = old_nodes[n['id']]
            assert all(n[k] == p[k] for k in ['links', 'x', 'y', 'progress']), (r['seed'], 'board graph changed')
            assert (n['role'] == 1) == (p['role'] == 1), (r['seed'], 'Graveyard reservation changed')
        assert r['weather_tracks'] == old['weather_tracks'], (r['seed'], 'weather rerolled')
        for stage in range(3):
            ns = [n for n in r['nodes'] if band(n) == stage]
            villagers = sum(n['role'] == 2 for n in ns)
            assert (2 <= villagers <= 3 if stage == 0 else 1 <= villagers <= 3 if stage == 1 else villagers == 0), (r['seed'], stage, villagers)
            assert 2 * sum(n['role'] == 0 for n in ns) > len(ns), (r['seed'], stage, 'Travel majority')
            assert all(n['price'] == (0 if stage == 0 else 3) for n in ns if n['role'] == 2)
        assert opening_knowledge(r), (r['seed'], 'opening knowledge skipped')
        old_total = sum(n['role'] == 2 for n in old['nodes'])
        new_total = sum(n['role'] == 2 for n in r['nodes'])
        changed['fewer' if new_total < old_total else 'equal' if new_total == old_total else 'more'] += 1
        assert r['max_graveyards_any_path'] <= 2 and r['unique_graveyard_layouts']
        assert r['max_adverse_streak'] <= 2
    return dict(changed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ['before', 'after', 'output']:
        parser.add_argument('--' + option, type=Path, required=True)
    args = parser.parse_args()
    before = json.loads(args.before.read_text(encoding='utf-8-sig'))
    after = json.loads(args.after.read_text(encoding='utf-8-sig'))
    changes = validate(before, after)
    b, a = summarise(before), summarise(after)
    assert a['villagers_per_board']['mean'] < b['villagers_per_board']['mean']
    assert a['bands'][0]['villagers_per_board']['mean'] > a['bands'][1]['villagers_per_board']['mean']
    tutorial = next(r for r in after['rows'] if r['seed'] == 175)
    summary = {'before': b, 'after': a, 'per_seed_total_change': changes,
               'average_reduction_percent': round(100 * (1 - a['villagers_per_board']['mean'] / b['villagers_per_board']['mean']), 3),
               'preserved_on_every_seed': ['node positions', 'road links', 'graph progression', 'Graveyard nodes', 'three weather tracks'],
               'tutorial': {k: tutorial[k] for k in ['seed', 'certified', 'certificate_replayed', 'greedy_win', 'random_wins_of_4', 'optimal_time', 'deadline', 'food_spent', 'static_equipment_failures']},
               'source_sha256': {label: hashlib.sha256(p.read_bytes()).hexdigest() for label, p in [('before', args.before), ('after', args.after)]}}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(summary, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(summary, indent=2))


if __name__ == '__main__':
    main()
