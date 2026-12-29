"""One single-function damage per function in the draw package.

Each entry maps a function name to (relative file, original function text, damaged function text).
The original/damaged text is the whole function block, so the pattern is unique in its file.
"""
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
PKG = os.path.dirname(HERE)
FILES = [
    ('types.blood', 'types.blood'),
    ('meme_texture.blood', 'meme_texture.blood'),
    ('quad_drawer.blood', 'quad_drawer.blood'),
    ('params.blood', 'params.blood'),
    ('fs_quad_drawer.blood', 'fs_quad_drawer.blood'),
    ('overlay_texture.blood', 'overlay_texture.blood'),
]

# Explicit overrides where the generic rules cannot produce a caught, compiling damage.
def rep(old, new):
    def f(body):
        assert old in body, old
        return body.replace(old, new, 1)
    return f


OVERRIDES = {
    'types.blood::quad_vertex_zero':
        rep('u2: 0.0, v2: 0.0', 'u2: 1.0, v2: 0.0'),
    'types.blood::TextureTable.register_loaded':
        rep('LoadedTex { name: name.clone(), engine_id: id, width, height }',
            'LoadedTex { name: name.clone(), engine_id: id + 100, width, height }'),
    'types.blood::TextureTable.register_atlas':
        rep('engine_id: page_id', 'engine_id: page_id + 1'),
    'types.blood::TextureTable.ensure_loaded':
        rep('    tab.loaded.push(LoadedTex { name: name.clone(), engine_id: id, width, height })\n    id\n}',
            '    tab.loaded.push(LoadedTex { name: name.clone(), engine_id: id, width, height })\n    id + 100\n}'),
    'types.blood::TextureTable.find_loaded_id':
        rep('tab.loaded[i.to_u64()].engine_id',
            'tab.loaded[i.to_u64()].engine_id + 1'),
    'types.blood::TextureTable.find_atlas_index':
        rep('tab.atlas[i].key == key', 'tab.atlas[i].key != key'),
    'types.blood::path_strip_extension':
        rep('normalized.byte(j) == 46', 'normalized.byte(j) == 47'),
    'meme_texture.blood::MemeTexture.get_name':
        rep('t.name.clone()', '"$' + '{t.name}y"'),
    'meme_texture.blood::MemeTexture.set_byte66':
        rep('t.byte66 = v', 't.byte66 = v ^ 1'),
    'meme_texture.blood::MemeTexture.create_texture':
        rep('t.engine_id = id', 't.engine_id = id + 1'),
    'meme_texture.blood::MemeTexture.draw_uv':
        rep('let mapped_u1 = (u1 * t.uv_width) + t.u_offset',
            'let mapped_u1 = (u1 * t.uv_width) + t.u_offset + 0.125'),
    'meme_texture.blood::MemeTexture.draw_other':
        rep('other_uv_width_copy + t.u_offset', 'other_uv_width_copy + t.u_offset + 0.125'),
    'meme_texture.blood::MemeTexture.begin_shape':
        rep('while i < un { t.canvas[i] = clear_value; i += 1 }',
            'while i < un { t.canvas[i] = clear_value ^ 1; i += 1 }'),
    'meme_texture.blood::write_u32_le':
        rep('bytes[at] = (value & 255u32).to_u8()',
            'bytes[at] = ((value & 255u32) ^ 1).to_u8()'),
    'meme_texture.blood::MemeTexture.apply_canvas':
        rep('if n < 2 { return }', 'if n < 100 { return }'),
    'meme_texture.blood::MemeTexture.on_device_lost':
        rep('pub fn MemeTexture.on_device_lost(t: MemeTexture) {\n}',
            'pub fn MemeTexture.on_device_lost(t: MemeTexture) {\n    let _ = t.pixels[1000000u64]\n}'),
    'quad_drawer.blood::param_record_zero':
        rep('tex0: 0, tex1: 0', 'tex0: 1, tex1: 0'),
    'quad_drawer.blood::map_cmp_enum':
        rep('_ => 8,', '_ => 9,'),
    'quad_drawer.blood::make_upload_params':
        rep('p.pass_index = 2', 'p.pass_index = 3'),
    'quad_drawer.blood::QuadDrawer.upload_state_params':
        rep('e.set_ptr(p.tex0)', 'e.set_ptr(p.tex0 + 1)'),
    'quad_drawer.blood::QuadDrawer.end_frame':
        rep('pub fn QuadDrawer.end_frame(q: QuadDrawer) {\n}',
            'pub fn QuadDrawer.end_frame(q: QuadDrawer) {\n    let _ = q.vertices[1000000u64]\n}'),
    'quad_drawer.blood::QuadDrawer.handle_ec_core_event':
        rep('if active == 0 { q.suspended = true }', 'if active == 0 { q.base_pos += 7 }'),
    'quad_drawer.blood::clip_lerp_vertex':
        rep('out[i] = (cur[i] - prev[i]) * t + prev[i]',
            'out[i] = (cur[i] - prev[i]) * t - prev[i]'),
    'quad_drawer.blood::quad_drawer_submit':
        rep('req.corners[ci].x = req.corners[ci].x - 0.5',
            'req.corners[ci].x = req.corners[ci].x - 0.25'),
    'params.blood::param_event_blank':
        rep('ParamEvent { name, kind,', 'ParamEvent { name: name + 1, kind,'),
    'params.blood::ParamEvent.set_float':
        rep('e.vals[0] = value', 'e.vals[0] = value + 1.0'),
    'params.blood::ParamEvent.set_slice4':
        rep('e.kind = 0', 'e.kind = 1'),
    'params.blood::ParamEvent.set_floats':
        rep('e.kind = 0', 'e.kind = 1'),
    'fs_quad_drawer.blood::fs_record_zero':
        rep('primitive_count: 0', 'primitive_count: 1'),
    'fs_quad_drawer.blood::fs_zeros':
        rep('let i = 0u64', 'let i = 1u64'),
    'fs_quad_drawer.blood::fs_dimension_value_zero':
        rep('records: [fs_record_zero(), fs_record_zero()]',
            'records: [FsDrawRecord { base_vertex: 0, vertex_count: 0, start_index: 0, primitive_count: 1 }, fs_record_zero()]'),
    'fs_quad_drawer.blood::FsQuadDrawer.new':
        rep('index_cursor: 0', 'index_cursor: 1'),
    'fs_quad_drawer.blood::FsQuadDrawer.refresh_cached_glow_taps':
        rep('let inv_w = d.cache[i].value.inverse_size[0].to_f64()',
            'let inv_w = d.cache[i].value.inverse_size[1].to_f64()'),
    'fs_quad_drawer.blood::build_glow_taps':
        rep('let pair_base: [f64; 4] = [0.0, 2.0, 4.0, 6.0]',
            'let pair_base: [f64; 4] = [1.0, 2.0, 4.0, 6.0]'),
    'fs_quad_drawer.blood::build_scale_down4x4':
        rep('let inv_w = v.inverse_size[0].to_f64()', 'let inv_w = v.inverse_size[1].to_f64()'),
    'fs_quad_drawer.blood::build_scale_down4x4_linear':
        rep('let inv_w = v.inverse_size[0].to_f64()', 'let inv_w = v.inverse_size[1].to_f64()'),
    'fs_quad_drawer.blood::build_bloom_offsets':
        rep('let inv_w = v.inverse_size[0].to_f64()', 'let inv_w = v.inverse_size[1].to_f64()'),
    'fs_quad_drawer.blood::build_gaussian15_horizontal':
        rep('let inv_w = v.inverse_size[0].to_f64()', 'let inv_w = v.inverse_size[1].to_f64()'),
    'fs_quad_drawer.blood::build_gaussian15_vertical':
        rep('let inv_h = v.inverse_size[1].to_f64()', 'let inv_h = v.inverse_size[0].to_f64()'),
    'fs_quad_drawer.blood::FsQuadDrawer.find_dimension':
        rep('return i.to_i64()', 'return 0i64'),
    'fs_quad_drawer.blood::FsQuadDrawer.dimension_index':
        rep('d.cache.len() - 1u64', '0u64'),
    'fs_quad_drawer.blood::FsQuadDrawer.ensure_hemi_quad':
        rep('let idx = d.dimension_index(width, height)', 'let idx = 0u64'),
    'fs_quad_drawer.blood::mat4_inverse':
        rep('let inv: f32 = 1.0 / det', 'let inv: f32 = 2.0 / det'),
    'fs_quad_drawer.blood::push_event':
        rep('d.events.push(e)', 'let _ = e;'),
    'fs_quad_drawer.blood::push_slice4_cache':
        rep('i < 64', 'i < 60'),
    'fs_quad_drawer.blood::push_floats_cache':
        rep('e.n = count.to_u32()', 'e.n = count.to_u32() + 1u32'),
    'fs_quad_drawer.blood::push_floats_cache5':
        rep('e.kind = 0', 'e.kind = 1'),
    'fs_quad_drawer.blood::FsQuadDrawer.get_settings':
        rep('d.settings', 'fs_default_settings()'),
    'fs_quad_drawer.blood::set_fs_settings':
        rep('d.settings = settings', 'd.settings = fs_default_settings()'),
    'fs_quad_drawer.blood::set_fs_blur_strength':
        rep('s.blur_strength = strength', 's.blur_strength = strength + 1.0'),
    'fs_quad_drawer.blood::fs_draw_viewport_quad':
        rep('FS_VIEWPORT_W.to_i32().to_u16()', 'FS_VIEWPORT_H.to_i32().to_u16()'),
    'fs_quad_drawer.blood::push_float':
        rep('e.set_float(value)', 'e.set_float(value + 1.0)'),
    'fs_quad_drawer.blood::push_ptr':
        rep('e.set_ptr(id)', 'e.set_ptr(id + 1)'),
    'overlay_texture.blood::ov_vertex_zero':
        rep('colour: 0, u: 0.0', 'colour: 1, u: 0.0'),
    'overlay_texture.blood::OverlayTexture.get_texture':
        rep('t.texture_name.clone()', '"$' + '{t.texture_name}y"'),
    'overlay_texture.blood::OverlayTexture.rebuild':
        rep('let clip_scale_x = inverse_width + inverse_width',
            'let clip_scale_x = inverse_width + inverse_width + inverse_width'),
    'overlay_texture.blood::OverlayTexture.draw':
        rep('b.vals[3] = t.alpha', 'b.vals[3] = t.alpha + 1.0'),
    'overlay_texture.blood::OverlayTexture.on_device_lost':
        rep('pub fn OverlayTexture.on_device_lost(t: OverlayTexture) {\n}',
            'pub fn OverlayTexture.on_device_lost(t: OverlayTexture) {\n    let _ = t.vertices[1000000u64]\n}'),
    'overlay_texture.blood::OverlayTexture.on_device_reset':
        rep('let _ = OverlayTexture.rebuild(mut t, true)',
            'let _ = OverlayTexture.rebuild(mut t, true)\n    t.draws += 3'),
    'overlay_texture.blood::OverlayTexture.on_device_destroy':
        rep('pub fn OverlayTexture.on_device_destroy(t: OverlayTexture) {\n}',
            'pub fn OverlayTexture.on_device_destroy(t: OverlayTexture) {\n    let _ = t.vertices[1000000u64]\n}'),
}
FN_RE = re.compile(r'^(?:pub\s+)?(?:priv\s+)?fn\s+([A-Za-z0-9_.]+)\s*\(')


def strip_code(line):
    out = []
    i = 0
    in_str = False
    while i < len(line):
        c = line[i]
        if in_str:
            if c == '\\' and i + 1 < len(line):
                i += 1
            elif c == '"':
                in_str = False
            out.append(' ')
        else:
            if c == '"':
                in_str = True
                out.append(' ')
            elif c == '/' and i + 1 < len(line) and line[i + 1] == '/':
                break
            else:
                out.append(c)
        i += 1
    return ''.join(out)


def functions(text):
    lines = text.splitlines(keepends=True)
    i = 0
    while i < len(lines):
        m = FN_RE.match(lines[i])
        if not m:
            i += 1
            continue
        start = i
        depth = 0
        seen = False
        while i < len(lines):
            code = strip_code(lines[i])
            depth += code.count('{') - code.count('}')
            if '{' in code:
                seen = True
            i += 1
            if seen and depth <= 0:
                break
        yield m.group(1), ''.join(lines[start:i])


def mutate_getter(sig, body):
    m = re.match(r'^(.*?\([^\n]*\)\s*->\s*([^\{]+?)\s*)\{\s*(.*?)\s*\}\s*$', body, re.S)
    if not m or '\n' in body.replace('\n', '') and body.count('\n') > 1:
        return None
    head, rtype, expr = m.group(1), m.group(2).strip(), m.group(3).strip()
    if ';' in expr or '{' in expr or expr.startswith('if') or expr.startswith('while'):
        return None
    if rtype == 'str':
        new_expr = expr + ' + "x"'
    elif rtype.startswith('['):
        parts = expr[1:-1].split(',') if expr.startswith('[') and expr.endswith(']') else None
        if not parts:
            return None
        parts[0] = parts[0].strip() + ' + 1.0'
        new_expr = '[' + ', '.join(parts) + ']'
    elif rtype == 'bool':
        new_expr = '!' + expr
    elif rtype == 'f32' or rtype == 'f64':
        new_expr = expr + ' + 1.0'
    elif rtype == 'u8':
        new_expr = expr + ' ^ 1'
    elif rtype in ('i32', 'u32', 'i64', 'u64', 'usize'):
        new_expr = expr + ' + 1'
    else:
        return None
    return head + '{ ' + new_expr + ' }\n'


def mutate_body(body):
    g = mutate_getter(None, body)
    if g:
        return g
    # string literal
    m = re.search(r'"([^"\\]*)"', body)
    if m:
        return body[:m.start()] + '"' + m.group(1) + 'x"' + body[m.end():]
    # boolean literal
    for old, new in ((' true', ' false'), (' false', ' true')):
        k = body.find(old)
        if k >= 0:
            return body[:k] + new + body[k + len(old):]
    # numeric literal not in a type or attribute
    for m in re.finditer(r'(?<![A-Za-z0-9_.])(\d+(?:\.\d+)?)(?![A-Za-z0-9_.])', body):
        s, e = m.span()
        before = body[max(0, s - 8):s]
        after = body[e:e + 2]
        if ';' in before and after.startswith(']'):
            continue
        lit = m.group(1)
        val = str(int(lit) + 1) if '.' not in lit else str(float(lit) + 1.0)
        if '.' not in lit and after and after[0] in 'uif' and body[e:e + 3] in ('u64', 'u32', 'u16', 'i64', 'i32', 'f32'):
            continue
        return body[:s] + val + body[e:]
    # binary operator
    for old, new in ((' == ', ' != '), (' != ', ' == '), (' <= ', ' < '), (' >= ', ' > '),
                     (' < ', ' <= '), (' > ', ' >= '), (' + ', ' - '), (' - ', ' + '),
                     (' * ', ' / '), (' / ', ' * '), (' && ', ' || '), (' || ', ' && '),
                     (' > ', ' >= ')):
        k = body.find(old)
        if k >= 0:
            return body[:k] + new + body[k + len(old):]
    # statement call: drop the last call suffix inside a one-line void function
    m = re.match(r'^(.*\{\s*)([A-Za-z0-9_.]+\([^;{}]*\))(\s*\}\s*)$', body, re.S)
    if m:
        return m.group(1) + m.group(2).replace('(', '(0 * 0 + 0) * 0 + 0 + (', 1) + m.group(3)
    return None


def build():
    out = {}
    for rel, fname in FILES:
        text = open(os.path.join(PKG, fname)).read()
        for name, body in functions(text):
            key = fname + '::' + name
            if key in OVERRIDES:
                out[key] = (rel, body, OVERRIDES[key](body))
                continue
            new = mutate_body(body)
            if new is None or new == body:
                continue
            out[key] = (rel, body, new)
    return out


MUTATIONS = build()
