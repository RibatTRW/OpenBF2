#!/usr/bin/env python3
"""Deterministic mixed command script for the D11 parity oracle and Blood runner."""
import random
import struct

def fb(x):
    return struct.unpack('<I', struct.pack('<f', float(x)))[0]

def randf(r):
    # bounded, mostly ordinary pixels/UVs with a few extremes
    k = r.randrange(10)
    if k == 0:
        return r.choice([0.0, -0.0, 1.0, -1.0, 0.5, 2.5, -3.25])
    if k == 1:
        return r.uniform(-4.0, 8.0)
    return round(r.uniform(0.0, 1.0), 6)

def rand_cmd(r, state):
    """Pick one command valid for both implementations given the tracked state."""
    choices = ['m_set', 'm_create', 'm_release', 'm_set66', 'm_draw_uv', 'm_draw_other',
               'qd_submit', 'qd_flush', 'qd_begin', 'qd_end', 'qd_reset', 'qd_core',
               'qd_lost', 'qd_on_reset', 'fs_pass', 'fs_hemi', 'fs_tinnitus', 'fs_source',
               'fs_blit', 'fs_quad', 'fs_viewport', 'fs_settings', 'fs_blur', 'fs_recip',
               'fs_half', 'ov_set_size', 'ov_set_pos', 'ov_set_alpha', 'ov_set_tex',
               'ov_set_word', 'ov_draw', 'ov_reset', 'ov_lost', 'ov_destroy']
    for s in range(4):
        if state[s]['canvas'] is not None:
            choices += ['m_begin', 'm_plot', 'm_fill']
        if state[s]['pixels']:
            choices += ['m_apply', 'm_lost', 'm_reset']
    cmd = r.choice(choices)
    return cmd

def arg_req(r, s2):
    parts = []
    has_clip = r.randrange(2)
    cx, cy = randf(r), randf(r)
    cw, ch = randf(r), randf(r)
    blend = r.randrange(256)
    dw08 = r.choice([1, 2, 3, 0x44, 0x1234, r.randrange(1 << 32)])
    dw0c = r.choice([0, 1, 5, 0x10, r.randrange(1 << 32)])
    dw10 = r.choice([1, 0, 2, 0x300, r.randrange(1 << 32)])
    dw14 = r.choice([0, 1, 0x55, r.randrange(1 << 32)])
    b18 = r.randrange(256)
    parts += [has_clip, fb(cx), fb(cy), fb(cw), fb(ch), blend, dw08, dw0c, dw10, dw14, b18]
    for _ in range(4):
        for _k in range(3):
            parts.append(fb(randf(r)))
        for _k in range(4):
            parts.append(fb(round(r.uniform(0.0, 1.0), 6)))
    return parts

def ensure_slot(state, r, slot, need_pixels=False, need_canvas=False):
    s = state[slot]
    if need_pixels and not s['pixels']:
        return ['m_create', str(slot)]
    if need_canvas and s['canvas'] is None:
        if not (s['pixels'] and s['page_n'] > 0):
            return ['m_create', str(slot)]
        return ['m_begin', str(slot), str(r.randrange(4))]
    return None

def generate(count=1000, seed=11011, prologue=True):
    r = random.Random(seed)
    lines = []
    state = []
    for i in range(4):
        state.append({'pixels': False, 'canvas': None, 'page_n': 0, 'has': False, 'w': 0, 'h': 0})
    fs = {'grid1': set(), 'records': set(), 'v': 0, 'i': 0}

    def fs_grid_for(w, h, grid):
        key = (w, h, grid)
        if key in fs['records']:
            return grid
        if grid == 1 and len(fs['grid1']) >= 2:
            grid = 0
            key = (w, h, 0)
            if key in fs['records']:
                return 0
        add_v, add_i = (121, 600) if grid == 1 else (4, 6)
        if fs['v'] + add_v > 514 or fs['i'] + add_i > 1536:
            if grid == 1:
                grid = 0
                key = (w, h, 0)
                if key in fs['records']:
                    return 0
                add_v, add_i = 4, 6
                if fs['v'] + add_v > 514 or fs['i'] + add_i > 1536:
                    return None
            else:
                return None
        fs['records'].add(key)
        if grid == 1:
            fs['grid1'].add(key)
        fs['v'] += add_v
        fs['i'] += add_i
        return grid

    def slot_dims(s):
        return (state[s]['w'], state[s]['h'])

    def loaded_dims(full):
        return {'tex0': (16, 8), 'tex1': (8, 8), 'tex2': (12, 4), 'tex3': (24, 12)}.get(full, (16, 16))

    def has_slots(min_n=1):
        return [i for i in range(4) if state[i]['has']]

    lines.append('treg tex0 16 8')
    lines.append('treg tex1 8 8')
    lines.append('treg tex2 12 4')
    lines.append('treg tex3 24 12')
    lines.append('atlas atlas/one.dds atlas/page 64 64 %d %d %d %d' % (fb(0.25), fb(0.5), fb(0.5), fb(0.25)))
    lines.append('m_create 0 16 8')
    state[0].update(pixels=True, page_n=128, has=True, w=16, h=8)
    lines.append('m_set 1 atlas/one -')
    state[1].update(has=True, pixels=False, page_n=4096, w=64, h=64)
    lines.append('m_create 2 8 8')
    state[2].update(pixels=True, page_n=64, has=True, w=8, h=8)
    lines.append('m_set 3 tex3 -')
    state[3].update(has=True, pixels=False, page_n=288, w=24, h=12)

    # prologue: one command of every category
    lines.append('qd_end')
    # fresh-slot non-clipped submit before any clipped draw, so zero-vertex defaults show
    early_req = [0, 0, 0, 0, 0, 1, 7, 8, 0xFFFFFFFF, 0xFFFFFFFF, 0] + [0] * 28
    lines.append('qd_submit -1 -1 ' + ' '.join(str(x) for x in early_req) + ' %d %d %d %d' % (fb(0.0), fb(0.0), fb(0.0), fb(0.0)))
    lines.append('m_begin 0 3')
    state[0]['canvas'] = 128
    lines.append('m_plot 0 7 8 %s %s %s %s %s %s %s %s' % tuple(fb(v) for v in [0.1,0.2, 0.9,0.2, 0.6,0.8, 0.2,0.6]))
    lines.append('m_fill 0 9')
    lines.append('m_apply 0 514')
    lines.append('m_set66 0 200')
    lines.append('m_set66 0 0')
    lines.append('m_draw_uv 0 -1 ' + ' '.join(str(x) for x in arg_req(r, -1)) + ' %d %d %d %d' % (fb(0.0), fb(0.0), fb(1.0), fb(1.0)))
    lines.append('m_draw_other 0 -1 -1 ' + ' '.join(str(x) for x in arg_req(r, -1)))
    lines.append('m_draw_other 0 1 -1 ' + ' '.join(str(x) for x in arg_req(r, -1)))
    lines.append('qd_submit 0 1 ' + ' '.join(str(x) for x in arg_req(r, 1)) + ' %d %d %d %d' % (fb(0.0), fb(0.0), fb(1.0), fb(1.0)))
    lines.append('qd_submit -1 -1 ' + ' '.join(str(x) for x in arg_req(r, -1)) + ' %d %d %d %d' % (fb(0.0), fb(0.0), fb(1.0), fb(1.0)))
    # helper defaults: zero corners and default state key so quad_request_empty stays observable
    default_req = [0, 0, 0, 0, 0, 1, 7, 8, 0xFFFFFFFF, 0xFFFFFFFF, 0] + [0] * 28
    lines.append('qd_submit 0 -1 ' + ' '.join(str(x) for x in default_req) + ' %d %d %d %d' % (fb(0.0), fb(0.0), fb(0.0), fb(0.0)))
    lines.append('qd_flush')
    lines.append('qd_begin')
    lines.append('qd_end')
    lines.append('qd_reset')
    lines.append('qd_core 3 4 1')
    lines.append('qd_core 5 15 0')
    lines.append('qd_lost')
    lines.append('qd_on_reset')
    lines.append('fs_pass 1 0 0 2 1')
    fs_grid_for(16, 8, 0)
    lines.append('fs_pass 4 1 0 2 0')
    fs_grid_for(16, 8, 1)
    # every pass constant case, reusing the one 16x8 dimension record
    for p in range(2, 44):
        lines.append('fs_pass %d 0 0 2 1' % p)
    lines.append('fs_hemi 0 2')
    lines.append('fs_tinnitus 0 2')
    lines.append('fs_source 2 0 1 1 0 1')
    fs_grid_for(64, 64, 0)
    lines.append('fs_source 3 1 0 0 0 0')
    lines.append('fs_blit 0')
    lines.append('fs_quad 32 16 0')
    fs_grid_for(32, 16, 0)
    lines.append('fs_quad 64 32 0')
    fs_grid_for(64, 32, 0)
    lines.append('fs_viewport 1')
    fs_grid_for(640, 480, 1)
    wts = [round(r.uniform(0.0, 1.0), 5) for _ in range(18)]
    lines.append('fs_settings ' + ' '.join(str(fb(w)) for w in wts) + ' %d %d' % (fb(0.75), fb(2.0)))
    lines.append('fs_blur ' + str(fb(1.5)))
    # after settings change, hit the two glow-tap pass cases so refreshed taps are compared
    lines.append('fs_pass 25 0 0 2 1')
    lines.append('fs_pass 26 0 0 2 1')
    lines.append('fs_recip 16 8')
    lines.append('fs_half 64 32')
    lines.append('ov_set_size ' + str(fb(0.5)) + ' ' + str(fb(0.25)))
    lines.append('ov_set_pos ' + str(fb(0.25)) + ' ' + str(fb(0.75)))
    lines.append('ov_set_alpha ' + str(fb(0.5)))
    lines.append('ov_set_tex tex1')
    lines.append('ov_set_word 42')
    lines.append('ov_draw')
    lines.append('ov_reset')
    lines.append('ov_lost')
    lines.append('ov_destroy')

    emitted = 0
    while emitted < count:
        cmd = rand_cmd(r, state)
        s = r.randrange(4)
        if cmd == 'm_set':
            name = r.choice(['tex0', 'tex1', 'tex2', 'tex3', 'atlas/one', 'atlas/miss', 'sub\\dir\\pic'])
            prefix = r.choice(['', '', 'pre/'])
            lines.append('m_set %d %s %s' % (s, name, prefix if prefix else '-'))
            if name == 'atlas/one' and prefix == '':
                state[s].update(has=True, pixels=False, w=64, h=64, page_n=4096)
            else:
                lw, lh = loaded_dims(prefix + name)
                state[s].update(has=True, pixels=False, w=lw, h=lh, page_n=lw*lh)
        elif cmd == 'm_create':
            dims = [(2, 2), (4, 2), (4, 4), (6, 4), (8, 4), (8, 8), (12, 4), (16, 8), (24, 12), (16, 12), (24, 16)]
            if state[s]['canvas'] is not None:
                dims = [d for d in dims if d[0] * d[1] <= state[s]['canvas']]
            w, h = r.choice(dims)
            lines.append('m_create %d %d %d' % (s, w, h))
            state[s].update(pixels=True, has=True, w=w, h=h, page_n=w*h)
        elif cmd == 'm_release':
            lines.append('m_release %d' % s)
            state[s].update(has=False, pixels=False)
        elif cmd == 'm_set66':
            lines.append('m_set66 %d %d' % (s, r.randrange(256)))
        elif cmd == 'm_begin':
            if not state[s]['has']:
                c = state[s]['canvas']
                if c is None or c >= 24:
                    cw, ch = 6, 4
                elif c >= 16:
                    cw, ch = 4, 4
                elif c >= 8:
                    cw, ch = 4, 2
                else:
                    cw, ch = 2, 2
                lines.append('m_create %d %d %d' % (s, cw, ch))
                state[s].update(pixels=True, has=True, w=cw, h=ch, page_n=cw*ch)
            if state[s]['canvas'] is None:
                state[s]['canvas'] = state[s]['page_n']
            elif state[s]['page_n'] > state[s]['canvas']:
                cw, ch = (4, 4) if state[s]['canvas'] >= 16 else (2, 2)
                lines.append('m_create %d %d %d' % (s, cw, ch))
                state[s].update(pixels=True, has=True, w=cw, h=ch, page_n=cw*ch)
            lines.append('m_begin %d %d' % (s, r.randrange(4)))
        elif cmd in ('m_plot', 'm_fill'):
            if not state[s]['has']:
                cw, ch = (6, 4) if (state[s]['canvas'] is None or state[s]['canvas'] >= 24) else ((4, 4) if state[s]['canvas'] >= 16 else (2, 2))
                lines.append('m_create %d %d %d' % (s, cw, ch))
                state[s].update(pixels=True, has=True, w=cw, h=ch, page_n=cw*ch)
            if state[s]['canvas'] is None or state[s]['page_n'] > state[s]['canvas'] or not state[s]['pixels']:
                if state[s]['canvas'] is None or state[s]['page_n'] > state[s]['canvas']:
                    if state[s]['canvas'] is None:
                        cw, ch = 6, 4
                    elif state[s]['canvas'] >= 16:
                        cw, ch = 4, 4
                    else:
                        cw, ch = 2, 2
                    lines.append('m_create %d %d %d' % (s, cw, ch))
                    state[s].update(pixels=True, has=True, w=cw, h=ch, page_n=cw*ch)
                    if state[s]['canvas'] is None:
                        state[s]['canvas'] = cw*ch
                lines.append('m_begin %d 0' % s)
            if cmd == 'm_plot':
                n = r.choice([0, 2, 4, 6, 8, 10])
                pts = [fb(round(r.uniform(0.02, 0.95), 5)) for _ in range(n)]
                lines.append('m_plot %d %d %d %s' % (s, r.randrange(256), n, ' '.join(str(x) for x in pts)))
            else:
                lines.append('m_fill %d %d' % (s, r.randrange(256)))
        elif cmd == 'm_apply':
            if not state[s]['pixels'] or state[s]['page_n'] <= 0:
                cw, ch = (6, 4) if (state[s]['canvas'] is None or state[s]['canvas'] >= 24) else ((4, 4) if state[s]['canvas'] >= 16 else (2, 2))
                lines.append('m_create %d %d %d' % (s, cw, ch))
                state[s].update(pixels=True, has=True, w=cw, h=ch, page_n=cw*ch)
            if state[s]['canvas'] is None or state[s]['page_n'] > state[s]['canvas']:
                if state[s]['canvas'] is None:
                    state[s]['canvas'] = state[s]['page_n']
                else:
                    cw, ch = (4, 4) if state[s]['canvas'] >= 16 else (2, 2)
                    lines.append('m_create %d %d %d' % (s, cw, ch))
                    state[s].update(pixels=True, has=True, w=cw, h=ch, page_n=cw*ch)
                lines.append('m_begin %d 0' % s)
            mode = r.choice([0x102, 0x103, 0x202, 0x203, 0x302, 0x303, 0x402, 0x403, 0x502, 0x503, 0x602, 0x603, 0x702, 0x703, 0x506, 0x605, 0, 0x800, r.choice([0x102,0x103,0x202,0x203,0x302,0x303,0x402,0x403,0x502,0x503,0x602,0x603,0x702,0x703])])
            lines.append('m_apply %d %d' % (s, mode))
        elif cmd in ('m_lost', 'm_reset'):
            if state[s]['pixels']:
                lines.append('%s %d' % (cmd, s))
        elif cmd == 'm_draw_uv':
            s2 = r.choice([-1, -1, 0, 1, 2, 3])
            lines.append('m_draw_uv %d %d %s %d %d %d %d' % (s, s2, ' '.join(str(x) for x in arg_req(r, s2)), fb(randf(r)), fb(randf(r)), fb(randf(r)), fb(randf(r))))
        elif cmd == 'm_draw_other':
            oth = r.choice([-1, 0, 1, 2, 3])
            s2 = r.choice([-1, 0, 1, 2, 3])
            lines.append('m_draw_other %d %d %d %s' % (s, oth, s2, ' '.join(str(x) for x in arg_req(r, s2))))
        elif cmd == 'qd_submit':
            s1 = r.choice([-1, 0, 1, 2, 3])
            s2 = r.choice([-1, 0, 1, 2, 3])
            lines.append('qd_submit %d %d %s %d %d %d %d' % (s1, s2, ' '.join(str(x) for x in arg_req(r, s2)), fb(randf(r)), fb(randf(r)), fb(randf(r)), fb(randf(r))))
        elif cmd in ('qd_flush', 'qd_begin', 'qd_end', 'qd_reset', 'qd_lost', 'qd_on_reset'):
            lines.append(cmd)
        elif cmd == 'qd_core':
            if r.randrange(4) == 0:
                lines.append('qd_core 5 15 %d' % r.randrange(3))
            else:
                lines.append('qd_core %d %d %d' % (r.randrange(5), r.randrange(8), r.randrange(3)))
        elif cmd in ('fs_pass', 'fs_hemi', 'fs_tinnitus', 'fs_source', 'fs_blit', 'fs_quad', 'fs_viewport'):
            hs = has_slots()
            if not hs:
                lines.append('ov_draw')
                emitted += 1
                continue
            if cmd == 'fs_pass':
                src = r.choice(hs); dst = r.choice(hs)
                w, h = slot_dims(src); g = fs_grid_for(w, h, r.choice([0, 1]))
                if g is None: g = 0
                lines.append('fs_pass %d %d %d %d %d' % (r.randrange(1, 16), g, src, dst, r.randrange(2)))
            elif cmd == 'fs_hemi':
                src = r.choice(hs); dst = r.choice(hs)
                w, h = slot_dims(src)
                if (w, h, 0) not in fs['records'] and fs_grid_for(w, h, 0) is None:
                    lines.append('ov_draw'); emitted += 1; continue
                fs_grid_for(w, h, 0)
                lines.append('fs_hemi %d %d' % (src, dst))
            elif cmd == 'fs_tinnitus':
                src = r.choice(hs); dst = r.choice(hs)
                w, h = slot_dims(src)
                g = fs_grid_for(w, h, 1)
                if g != 1:
                    # fall back to a grid draw with the same width/height
                    lines.append('fs_quad %d %d %d' % (w, h, 0))
                else:
                    lines.append('fs_tinnitus %d %d' % (src, dst))
            elif cmd == 'fs_source':
                src = r.choice(hs)
                w, h = slot_dims(src)
                g = fs_grid_for(w, h, r.choice([0, 1]))
                if g is None: g = 0
                lines.append('fs_source %d %d %d %d %d %d' % (r.randrange(1, 16), src, r.randrange(2), r.randrange(2), g, r.randrange(2)))
            elif cmd == 'fs_blit':
                src = r.choice(hs)
                w, h = slot_dims(src)
                if (w, h, 0) not in fs['records'] and fs_grid_for(w, h, 0) is None:
                    lines.append('ov_draw'); emitted += 1; continue
                fs_grid_for(w, h, 0)
                lines.append('fs_blit %d' % src)
            elif cmd == 'fs_quad':
                w = r.choice([8, 16, 32, 64]); h = r.choice([8, 16, 32, 64])
                g = fs_grid_for(w, h, r.choice([0, 1]))
                if g is None:
                    lines.append('ov_draw'); emitted += 1; continue
                lines.append('fs_quad %d %d %d' % (w, h, g))
            else:
                g = fs_grid_for(640, 480, r.choice([0, 1]))
                if g is None:
                    lines.append('ov_draw'); emitted += 1; continue
                lines.append('fs_viewport %d' % g)
        elif cmd == 'fs_settings':
            wts = [round(r.uniform(0.0, 1.0), 5) for _ in range(18)]
            lines.append('fs_settings ' + ' '.join(str(fb(w)) for w in wts) + ' %d %d' % (fb(round(r.uniform(0.0, 1.0), 5)), fb(round(r.uniform(0.0, 4.0), 5))))
        elif cmd == 'fs_blur':
            lines.append('fs_blur ' + str(fb(round(r.uniform(0.0, 4.0), 5))))
        elif cmd in ('fs_recip', 'fs_half'):
            lines.append('%s %d %d' % (cmd, r.choice([1, 2, 4, 8, 16, 64, 256, 1000]), r.choice([1, 2, 4, 8, 16, 32, 512])))
        elif cmd == 'ov_set_size':
            lines.append('ov_set_size %d %d' % (fb(randf(r)), fb(randf(r))))
        elif cmd == 'ov_set_pos':
            lines.append('ov_set_pos %d %d' % (fb(randf(r)), fb(randf(r))))
        elif cmd == 'ov_set_alpha':
            lines.append('ov_set_alpha %d' % fb(randf(r)))
        elif cmd == 'ov_set_tex':
            lines.append('ov_set_tex %s' % r.choice(['tex0', 'tex1', 'tex2', 'tex3', 'atlas/one', '-']))
        elif cmd == 'ov_set_word':
            lines.append('ov_set_word %d' % r.choice([0, 1, 42, 0xdeadbeef, r.randrange(1 << 32)]))
        elif cmd in ('ov_draw', 'ov_reset', 'ov_lost', 'ov_destroy'):
            lines.append(cmd)
        else:
            raise AssertionError(cmd)
        emitted += 1
    return lines

if __name__ == '__main__':
    import sys
    count = int(sys.argv[1]) if len(sys.argv) > 1 else 1000
    seed = int(sys.argv[2]) if len(sys.argv) > 2 else 11011
    print('\n'.join(generate(count, seed)))
