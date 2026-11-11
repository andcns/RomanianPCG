"""Storage for uniform terrain-relative instance batches."""


def pack(records):
    return ','.join(f'{x:.3f},{y:.3f},{z:.3f},{yaw:.5f},{scale:.8f},{weight:.8f}'
                    for x,y,z,yaw,scale,weight in records)


def unpack(batch):
    if not batch:
        return
    fields = batch.split(',')
    if len(fields)%6:
        raise ValueError('Expected six fields per scatter record')
    for index in range(0,len(fields),6):
        yield tuple(map(float,fields[index:index+6]))


def pack_boundary(spans):
    """Pack pairs of (x, y, base z, terrace weight) anchors."""
    return ','.join(f'{x:.3f},{y:.3f},{z:.3f},{weight:.7f}'
                    for span in spans for x,y,z,weight in span)
