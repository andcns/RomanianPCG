"""Build deterministic route graphs independently of biome terrain and art."""
from collections import defaultdict, deque
from random import Random


def route_through(waypoints, neighbors, can_enter, seed):
    """Join authored waypoints using a seeded choice among shortest walks.

    Neighbors must return cells in a stable order. Run once per main route,
    branch or loop, then pass the resulting walks to compile_network.
    """
    if len(waypoints)<2:
        raise ValueError('A route requires at least two waypoints')
    rng = Random(seed)
    walk = [waypoints[0]]
    for start,goal in zip(waypoints,waypoints[1:]):
        if not can_enter(start) or not can_enter(goal):
            raise ValueError(f'Blocked route waypoint {start} or {goal}')
        queue = deque([start])
        parent = {start:None}
        while queue and goal not in parent:
            cell = queue.popleft()
            choices = list(neighbors(cell))
            rng.shuffle(choices)
            for nxt in choices:
                if nxt not in parent and can_enter(nxt):
                    parent[nxt] = cell
                    queue.append(nxt)
        if goal not in parent:
            raise ValueError(f'No traversable route from {start} to {goal}')
        segment = []
        cell = goal
        while cell!=start:
            segment.append(cell)
            cell = parent[cell]
        walk.extend(reversed(segment))
    return walk


def compile_network(paths, catalog, direction, directions=6, overrides=None):
    """Return connection masks and ordered per-mesh slots for connected paths.

    Direction IDs must be clockwise or counterclockwise, with opposites half
    a turn apart. Catalog values are (asset, native connection mask). The
    optional overrides are (slot, rotation step, visual mask) for threshold
    meshes whose visual opening differs from their logical endpoint.
    """
    if directions<4 or directions%2:
        raise ValueError('The route grid needs an even number of directions')
    masks = defaultdict(int)
    for path in paths:
        for a,b in zip(path,path[1:]):
            step = direction(a,b)
            if not 0<=step<directions:
                raise ValueError(f'Invalid route edge {a} to {b}')
            masks[a] |= 1<<step
            masks[b] |= 1<<((step+directions//2)%directions)
    recipes = {}
    bits = (1<<directions)-1
    for name,(_,native) in catalog.items():
        for turn in range(directions):
            mask = ((native<<turn)|(native>>(directions-turn)))&bits
            recipes.setdefault(mask,(name,turn))
    slots = {name:[] for name in catalog}
    overrides = overrides or {}
    for cell,mask in masks.items():
        if cell in overrides:
            slot,turn,visual_mask = overrides[cell]
        else:
            if mask not in recipes:
                raise ValueError(f'No route mesh for mask {mask:b} at {cell}')
            slot,turn = recipes[mask]
            visual_mask = mask
        slots[slot].append((cell,turn,visual_mask))
    return dict(masks),slots
