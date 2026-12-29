#!/usr/bin/env python3
"""Parity check for the D9 menu controls (blood/pkg/menu/lists).

Builds the C++ oracle from the real Code/BF2/Menu + BFMeme sources and the Blood
runner from a scratch copy of the package, runs both on the made-up operation
script, normalizes numbers to 3 decimals and reports every differing cell.
Also verifies that one-line breaks in each control function are caught.

Usage: BLOOD=<blood> python3 blood/pkg/menu/lists/compare.py [--work DIR] [--oracle EXE]
"""
import argparse
import tempfile
import os
import pathlib
import re
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[3]
BFMEME = REPO / "Code/BF2/External/BFMeme"
ORACLE_SRC = HERE / "oracle.cpp"

BFMEME_SOURCES = [
    "Object.cpp", "TypeDescriptor.cpp", "Node.cpp", "TransformNode.cpp",
    "SplitNode.cpp", "PictureNode.cpp", "CullNode.cpp", "EffectNode.cpp",
    "ShowEffectNode.cpp", "SliderNode.cpp", "Quad.cpp", "Effect.cpp",
    "ColorEffect.cpp", "AlphaFadeEffect.cpp", "BlendFuncEffect.cpp",
    "MoveEffect.cpp", "Data.cpp", "BoolData.cpp", "IntData.cpp",
    "FloatData.cpp", "LogicalData.cpp", "AndData.cpp", "OrData.cpp",
    "NotData.cpp", "EqualData.cpp", "NotEqualData.cpp", "LessData.cpp",
    "LessEqualData.cpp", "NodeState.cpp", "NamedObjectRegistry.cpp",
    "EventQueue.cpp", "InputNodeVisitors.cpp", "OStream.cpp", "IStream.cpp",
    "Tree.cpp", "Function.cpp", "Action.cpp", "Event.cpp", "System.cpp",
    "Stream.cpp", "../../Math/Vec3.cpp",
]
MENU_SOURCES = [
    "BfButtonNode.cpp", "Bf2ButtonNode.cpp", "Bf2PictureNode.cpp",
    "BfSliderNode.cpp", "BfFixedSliderNode.cpp", "Bf2SliderNode.cpp",
    "Bf2FixedSliderNode.cpp", "BfEditNode.cpp", "BfEditNodeInt.cpp",
    "Bf2EditNode.cpp", "BfEditData.cpp", "BfListBoxData.cpp",
    "BfNewListBoxNode.cpp", "Bf2NewListBoxNode.cpp",
    "BfGameMenu/BfListBoxNode.cpp",
]

SCRIPT = """
a new bf2button Pre
a tex 1 101
a action 0 11
a bounds 0 0 20 20
sys ptr 5 5
a e1 1 0 0
sys data OVER f 0
sys data CLK f -1
sys data ACTV f 0
sys data F f 0.5
sys data S s abc
sys data S s abc
sys data ID s 12
sys lock 0
sys mouse 0
sys owner 0
sys ptr 0 0
a new button
a tex 11 22 33
a action 5
a size 50 20
a bounds 10 20 50 20
a ext 1 1
a paint
sys ptr 25 30
a update 0.0
a e1 1 0 0
a paint
sys ptr 5 5
a update 0.0
a paint
sys ptr 10 30
a update 0.0
a paint
sys ptr 60 30
a update 0.0
a paint
sys ptr 35 20
a update 0.0
a paint
sys ptr 35 40
a update 0.0
a paint
sys ptr 50 35
a update 0.0
a paint
sys ptr 25 30
a update 0.0
a new navbutton
a tex 41 42 43
a action 7
a size 60 20
a index 2
a datanames OVER CLK ACTV
a bounds 0 0 60 20
sys ptr 0 10
sys owner 1
a update 0.0
a paint
sys ptr 10 10
a update 0.0
a e1 1 0 0
a e1 0 0 0
a paint
a overbutton 1
a update 0.0
a paint
a overbutton 0
a new selectbutton
a tex 51 52 53
a action 9
a size 60 20
a index 2
a datanames OVER CLK ACTV
a bounds 0 0 60 20
sys ptr 10 10
a update 0.0
a paint
a e1 1 0 0
sys ptr 100 100
a update 0.0
a paint
a field44 1
a new bf2button Butt
a tex 1 0
a tex 4 99
a tex 1 101
a tex 2 102
a tex 3 103
a action 0 11
a action 1 12
a action 2 13
a action 3 14
a altaction 0 15
a altaction 3 16
a mouse 2 3 40 24
a bounds 10 10 80 40
a ext 1 1
sys ptr 20 20
sys owner 0
a update 0.0
a e1 1 0 0
a e2 1
a e2 0
a e2 21
a e3 1
a e3 0
a e3 21
sys owner 0
a e1 1 0 0
a e2 1
a debug 1
a paint
a overcolor 0.5 0.25 0.75 1.0
a debug 0
a paint
sys ptr 100 100
a update 0.0
a new slider
a data F
a nums 0 10 2 1
a child 1
a bounds 0 0 100 10
a ext 1 1
sys ptr 30 5
sys lock 1
a update 0.1
a e1 1 0 1
a update 0.1
sys ptr 80 5
a update 0.1
a tick 0.3
sys mouse 0
a update 0.3
a tick 0.1
a e2 1
a e3 1 1
sys mouse 1
sys ptr 95 5
a update 0.1
a e1 1 0 1
a update 0.1
a e2 1
a new slider
a data F
a nums 0 10 2 1
a child 1
a bounds 0 0 100 10
a ext 1 1
sys lock 0
sys ptr 50 5
a e1 1 0 1
a e2 1
a ext 1 -2
sys lock 1
sys ptr 120 20
a update 0.1
sys mouse 0
a update 0.3
a update 0.3
sys lock 0
a ext 1 1
sys ptr 80 5
a e1 1 0 1
a e2 2
a ext 1 -2
a update 0.1
sys lock 0
a ext 1 1
a new fixedslider
a data F
a nums 0 10 2 2
a child 0
a bounds 0 0 100 10
sys ptr 50 5
a update 0.1
a e1 1 0 1
a update 0.1
sys ptr 90 5
a update 0.1
a e2 1
a new bf2slider
a data F
a nums 0 10 2 1
a bounds 0 0 100 10
sys ptr 40 5
a update 0.1
a new bf2fixedslider
a data F
a nums 0 10 2 2
a bounds 0 0 100 10
sys ptr 40 5
a update 0.1
a new edit
a bounds 0 0 80 12
sys editdata ED
a editdata ED
a strdata S
a valdata ID
a valdata F
a valdata ID
a max 8
a action 21
a flags 0 0 1 0
a color 0.25 0.5 0.75 1.0
a focused 1
a cursor 0
a e1 7 1 1
a e1 7 1 1
a e1 5 1 1
a e1 9 1 1
a e1 10 1 1
a e4 88 1 1
a e4 89 1 1
a update 0.2
a update 0.3
a bounds 0 0 8 12
sys ptr 8 5
a e1 1 1 1
a bounds 0 0 4 12
a focused 1
a e1 10 1 1
a bounds 0 0 80 12
a e1 14 1 1
a e1 15 1 1
a e1 18 1 1
a clear
a dsetfocus 1
a dqueuekey 7
a dqueuechar 90
a update 0.1
a dsetcursor 1
a e1 1 1 1
a new editint
a bounds 0 0 80 12
a editdata EI
a strdata S
a valdata ID
a intmax 4
a minmax 0 99
a action 22
a flags 0 0 1 0
a focused 1
a e1 7 1 1
a e4 53 1 1
a e1 1 1 1
a e1 14 1 1
a e1 15 1 1
a bounds 0 0 4 12
a focused 1
a e4 55 1 1
a e1 10 1 1
a bounds 0 0 80 12
a update 0.1
a clear
a dqueuekey 7
a update 0.1
a dqueuechar 55
a update 0.1
a dsetcursor 2
a new bf2edit BEd
a bounds 0 0 80 12
a editdata EB
a strdata S
a flags 0 0 1 0
a focused 1
a e4 65 1 1
a e1 14 1 1
a update 0.1
sys editdata ED
b new listdata
b create 61
b addcol 50 1 0
b addhidden
b addicon 20 18 1
b column 0
b append 0 hello 1 0 0 1 5
b appendpos 0 world 2 3 0 1 0 1 6
b appendimg 1 77 16 16 4 5 1 1 1 1
b append 2 txt 0.5 0.5 0.5 1 7
b setcell 0 0 wide 0.1 0.2 0.3 1 8 9
b setposcell 0 1 pos 1 2 0.2 0.3 0.4 1 10 11
b setimgcell 1 0 88 12 14 1 2 0.9 0.8 0.7 1 12
b highlight 0 1 0 0 1 0.25 0.5 0.75
b clearrow 1
b copyrow 0 1
b moverow 1 0
b insertcell 0 1 ins 0.6 0.7 0.8 1
b clearcell 0 0
b clearrows
b column 1
b selectrow 2 1
b selectrow 0 1
b row 0
b selectrow 0 1
b row 3
b cfg outline 1
b cfg visible 5
b cfg flags 1 0
b addcol 30 0 1
a new listnode
a bind
a cfg selectable 1
a cfg border 1
a cfg setfont 0 f0
a cfg setfont 2 f2
a cfg rowheight 14
a cfg spacing 2
a cfg bordersize 3
a cfg borderpart 4 top
a cfg borderpart 2 bottom
a cfg borderpart 1 left
a cfg borderpart 5 right
a cfg scrollwidth 6
a cfg scrolloffset 1
a cfg field109 1
a cfg width 200
a action select 31
a action field4c 32
a action focus 33
a action field54 34
a sound 68 41
a sound 6c 42
a sound 70 43
a bounds 0 0 200 100
a ext 1 1
sys ptr 20 30
sys owner 1
a update 0.1
b row 0
a e1 1
b row 1
a e1 6
a e1 8
a e1 19
a e1 20
a e1 11
a e1 12
a e1 1
b append 0 extra 1 1 1 1 9
b append 0 extra 1 1 1 1 9
b row 0
a e2 1
a e3 1
a enqueue 7
a update 0.1
a firstrow 2
b selectrow 0 1
a ensure
a firstrow 1
a e1 12
a e1 20
a field028 10
sys ptr 9.5 30
a update 0.1
a field030 20
a field02c 5
a field074 1
a update 0.1
a field074 0
a field07c 1
a update 0.1
a field080 0
a update 0.1
b column 0
b append 0 extra 1 1 1 1 9
b append 0 extra 1 1 1 1 9
b append 0 extra 1 1 1 1 9
b append 0 extra 1 1 1 1 9
b append 0 extra 1 1 1 1 9
a cfg rowcount 5
a cfg visible 2
a firstrow 0
a e1 12
a firstrow 0
a e1 20
b row 99
a ensure
a field074 1
a field07c 1
a field080 0
a e3 1
a e3 0
a new fixedslider
a data F
a nums 5 15 2 2
a child 0
a bounds 0 0 100 10
sys ptr 50 5
a update 0.1
a e1 1 0 1
a update 0.1
sys ptr 90 5
a update 0.1
a e2 1
sys data F f 2.5
a new editint
a bounds 0 0 80 12
a editdata EF
a strdata ID
a valdata F
a intmax 4
a minmax 0 99
a flags 0 0 1 0
a focused 0
a update 0.1
"""

# Each mutation is (name, file under blood/pkg/menu/lists, old, new).
MUTATIONS = [
    ('Lab.new', 'lists/controls.blood',
     '        owner: 0\n        lock: 0', '        owner: 1\n        lock: 0'),
    ('Lab.clear_op', 'lists/controls.blood',
     '    lab.acted = 0', '    lab.acted = 1'),
    ('Lab.find_data', 'lists/controls.blood',
     '        if lab.datas[i].name == name { return i.to_i32() }', '        if lab.datas[i].name != name { return i.to_i32() }'),
    ('Lab.set_float_data', 'lists/controls.blood',
     '        lab.datas[u].is_string = false', '        lab.datas[u].is_string = true'),
    ('Lab.set_string_data', 'lists/controls.blood',
     'pub fn Lab.set_string_data(mut lab: Lab, name: str, v: str) {\n    let idx = lab.find_data(name.clone())\n    if idx >= 0 {\n        let u = idx.to_u64()\n        lab.datas[u].is_string = true', 'pub fn Lab.set_string_data(mut lab: Lab, name: str, v: str) {\n    let idx = lab.find_data(name.clone())\n    if idx >= 0 {\n        let u = idx.to_u64()\n        lab.datas[u].is_string = false'),
    ('Lab.get_float', 'lists/controls.blood',
     '        return parse_f32_atof(d.s.clone())', '        return 0.0'),
    ('Lab.get_string', 'lists/controls.blood',
     '    if d.is_string { return d.s.clone() }\n    format_f32_text(d.f)', '    if d.is_string { return "" }\n    format_f32_text(d.f)'),
    ('Lab.get_string_len', 'lists/controls.blood',
     '    lab.get_string(name.clone()).len().to_i32()', '    0'),
    ('Lab.get_char', 'lists/controls.blood',
     '    s.byte(u).to_i32()\n}', '    32\n}'),
    ('Lab.store_string', 'lists/controls.blood',
     '    lab.datas[u].is_string = true\n    lab.datas[u].s = v.clone()\n    lab.datas[u].set_count += 1', '    lab.datas[u].is_string = false\n    lab.datas[u].s = v.clone()\n    lab.datas[u].set_count += 1'),
    ('Lab.store_float', 'lists/controls.blood',
     '    lab.set_float_data(name, v)\n}', '    lab.set_float_data(name, 0.0)\n}'),
    ('parse_f32_atof', 'lists/controls.blood',
     '    while i < n && (s.byte(i) == 32 || s.byte(i) == 9 || s.byte(i) == 10 || s.byte(i) == 13) { i += 1 }', '    while i < n && (s.byte(i) != 32 || s.byte(i) == 9 || s.byte(i) == 10 || s.byte(i) == 13) { i += 1 }'),
    ('format_f32_text', 'lists/controls.blood',
     '    let whole = if d != d { 0.0 } else { mag.floor() }', '    let whole = if d == d { 0.0 } else { mag.floor() }'),
    ('button_new', 'lists/controls.blood',
     '        current_picture: 0', '        current_picture: 1'),
    ('inside_button', 'lists/controls.blood',
     '    if !(x > bounds.x) { return false }', '    if !(x >= bounds.x) { return false }'),
    ('Lab.act', 'lists/controls.blood',
     '    if id != 0 { lab.acted = id }', '    if id == 0 { lab.acted = id }'),
    ('Lab.play_sound', 'lists/controls.blood',
     '    if sound != 0 { lab.sounds.push(sound) }', '    if sound == 0 { lab.sounds.push(sound) }'),
    ('button_update', 'lists/controls.blood',
     '    if c.clicked_index.len() > 0 {\n            let value = lab.get_float(c.clicked_index.clone())\n            if c.index == f32_trunc_i32(value) { c.current_picture = c.clicked_picture; return true }', '    if c.clicked_index.len() > 0 {\n            let value = lab.get_float(c.clicked_index.clone())\n            if c.index != f32_trunc_i32(value) { c.current_picture = c.clicked_picture; return true }'),
    ('button_e1', 'lists/controls.blood',
     '            if first == 1 && inside_button(lab, bounds, c.width, c.height) {', '            if first != 1 && inside_button(lab, bounds, c.width, c.height) {'),
    ('button_paint', 'lists/controls.blood',
     '        if c.current_picture != 0 { lab.draws.push("t${c.current_picture}") }', '        if c.current_picture == 0 { lab.draws.push("t${c.current_picture}") }'),
    ('bf2_button_new', 'lists/controls.blood',
     '        current_texture: 0', '        current_texture: 1'),
    ('bf2_button_set_texture', 'lists/controls.blood',
     '    if index == 2 { c.pressed_texture = texture; return true }', '    if index == 4 { c.pressed_texture = texture; return true }'),
    ('bf2_button_e1', 'lists/controls.blood',
     '        let id = c.actions[0]', '        let id = c.actions[1]'),
    ('bf2_button_e2', 'lists/controls.blood',
     '    if lab.owner != c.self_id { return false }\n    if first == 1 {\n        if c.pressed_texture != 0 { c.current_texture = c.pressed_texture }\n        if c.actions[3] != 0', '    if lab.owner == c.self_id { return false }\n    if first == 1 {\n        if c.pressed_texture != 0 { c.current_texture = c.pressed_texture }\n        if c.actions[3] != 0'),
    ('bf2_button_e3', 'lists/controls.blood',
     '    if first == 1 && c.normal_texture != 0 { c.current_texture = c.normal_texture }', '    if first == 2 && c.normal_texture != 0 { c.current_texture = c.normal_texture }'),
    ('bf2_button_update', 'lists/controls.blood',
     '            if c.actions[1] != 0 {\n                lab.act(c.actions[1])', '            if c.actions[1] != 0 {\n                lab.act(c.actions[0])'),
    ('bf2_button_paint', 'lists/controls.blood',
     '    if c.current_texture != 0 {', '    if c.current_texture == 0 {'),
    ('slider_new', 'lists/controls.blood',
     '    let min_v = 0.0', '    let min_v = 1.0'),
    ('slider_is_fixed', 'lists/controls.blood',
     'pub fn slider_is_fixed(c: SliderCtl) -> bool { c.kind == 1 || c.kind == 3 }', 'pub fn slider_is_fixed(c: SliderCtl) -> bool { true }'),
    ('slider_span', 'lists/controls.blood',
     '        c.maximum.to_f64() - c.minimum.to_f64()\n    }\n}', '        c.maximum.to_f64() + c.minimum.to_f64()\n    }\n}'),
    ('slider_thumb_extent', 'lists/controls.blood',
     '    (c.thumb_span.to_f64() / slider_span(c) * width.to_f64()).to_f32()', '    0.0'),
    ('slider_thumb_width_real', 'lists/controls.blood',
     '    if sp == 0.0 { return width }', '    if sp != 0.0 { return width }'),
    ('slider_sync_from_data', 'lists/controls.blood',
     '    if c.data.len() == 0 { return }', '    if c.data.len() != 0 { return }'),
    ('slider_press_held', 'lists/controls.blood',
     '    lab.lock > 0 && st.current < 0.0', '    lab.lock > 0 || st.current < 0.0'),
    ('clamp_point', 'lists/controls.blood',
     '        if right < p[0] { p[0] = right }', '        if right < p[0] { p[0] = bounds.x }'),
    ('slider_update_self', 'lists/controls.blood',
     '    if c.data.len() == 0 { return true }', '    if c.data.len() != 0 { return true }'),
    ('slider_e1', 'lists/controls.blood',
     '    if slider_press_held(lab, st) || first != 1 || second != 1 { return false }', '    if slider_press_held(lab, st) || first == 1 || second != 1 { return false }'),
    ('slider_e2', 'lists/controls.blood',
     '    if first == 1 && lab.lock > 0 {', '    if first != 1 && lab.lock > 0 {'),
    ('slider_e3', 'lists/controls.blood',
     '    slider_e2(mut lab, mut c, bounds, first)', '    false'),
    ('slider_update', 'lists/controls.blood',
     '    let enabled = !(decoded_state(st.target) < 1.0)\n    c.state = update_node_state(c.state, lab.lock, delta, inside, enabled)', '    let enabled = !(decoded_state(st.target) < 2.0)\n    c.state = update_node_state(c.state, lab.lock, delta, inside, enabled)'),
    ('edit_data_new', 'lists/controls.blood',
     '    EditDataCtl { name: name.clone(), nodes: [], active_node: 0, focus_locked: false, hide_text: false }', '    EditDataCtl { name: name.clone(), nodes: [], active_node: 0, focus_locked: true, hide_text: false }'),
    ('Lab.find_edit_data', 'lists/controls.blood',
     '        if lab.editdatas[i].name == name { return i.to_i32() }', '        if lab.editdatas[i].name != name { return i.to_i32() }'),
    ('Lab.ensure_edit_data', 'lists/controls.blood',
     '    if lab.find_edit_data(name.clone()) < 0 {', '    if lab.find_edit_data(name.clone()) < -1 {'),
    ('edit_new', 'lists/controls.blood',
     '        first_visible: 0', '        first_visible: 1'),
    ('glyph_metrics_for', 'lists/controls.blood',
     '    if ch == 32 {', '    if ch != 32 {'),
    ('edit_glyph_width', 'lists/controls.blood',
     '    (m.right_bearing.to_f64() + m.width.to_f64()) + m.left_bearing.to_f64()', '    (m.right_bearing.to_f64() - m.width.to_f64()) + m.left_bearing.to_f64()'),
    ('edit_update_visible_start', 'lists/controls.blood',
     '    if c.cursor <= c.first_visible { c.first_visible = c.cursor; return }', '    if c.cursor <= c.first_visible { c.first_visible = c.cursor + 1; return }'),
    ('edit_update_self', 'lists/controls.blood',
     '    let time = delta.to_f64() + c.blink_time.to_f64()', '    let time = delta.to_f64() - c.blink_time.to_f64()'),
    ('edit_e4', 'lists/controls.blood',
     '    if !c.focused || c.string_data.len() == 0 || character == 13 || character == 27 || character > 256 || character == 22 {', '    if !c.focused || c.string_data.len() != 0 || character == 13 || character == 27 || character > 256 || character == 22 {'),
    ('edit_e1', 'lists/controls.blood',
     '        if c.select_action != 0 {', '        if c.select_action == 0 {'),
    ('edit_data_clear', 'lists/controls.blood',
     '        c.cursor = 0\n    }\n}\n\npub fn edit_data_set_focus', '        c.cursor = 1\n    }\n}\n\npub fn edit_data_set_focus'),
    ('edit_data_set_focus', 'lists/controls.blood',
     '    if !d.focus_locked && d.active_node != 0 { c.focused = focus }', '    if !d.focus_locked && d.active_node == 0 { c.focused = focus }'),
    ('edit_data_queue_key', 'lists/controls.blood',
     '        c.pending_input = 1', '        c.pending_input = 2'),
    ('edit_data_queue_char', 'lists/controls.blood',
     '        c.pending_input = 2', '        c.pending_input = 3'),
    ('edit_data_set_cursor', 'lists/controls.blood',
     '    c.cursor = cursor', '    c.cursor = 0'),
    ('editint_update_self', 'lists/controls.blood',
     '    let time = (delta.to_f64() + c.int_blink_time.to_f64()).to_f32()', '    let time = (delta.to_f64() - c.int_blink_time.to_f64()).to_f32()'),
    ('editint_update_visible_start', 'lists/controls.blood',
     '        if next <= 0.0 { c.int_first_visible = index + 1; return }', '        if next <= 0.0 { c.int_first_visible = index + 2; return }'),
    ('editint_e1', 'lists/controls.blood',
     '            let cu = if key == 14 { c.int_cursor.to_u64() } else { (c.int_cursor - 1).to_u64() }\n            if cu < buf.len() { buf = bytes_remove_at(buf, cu) }', '            let cu = if key == 14 { c.int_cursor.to_u64() } else { (c.int_cursor - 1).to_u64() }\n            if cu >= buf.len() { buf = bytes_remove_at(buf, cu) }'),
    ('editint_e4', 'lists/controls.blood',
     '    if !c.int_focused || c.int_string.len() == 0 || c.int_value.len() == 0 || character == 13 || character == 27 || character < 48 || character > 57 {', '    if !c.int_focused || c.int_string.len() != 0 || c.int_value.len() == 0 || character == 13 || character == 27 || character < 48 || character > 57 {'),
    ('bytes_insert_at', 'lists/controls.blood',
     '        if i == pos { out.push(value) }', '        if i != pos { out.push(value) }'),
    ('bytes_remove_at', 'lists/controls.blood',
     '        if i != pos { out.push(src[i]) }', '        if i == pos { out.push(src[i]) }'),
    ('cells_insert_at', 'lists/controls.blood',
     '        if i == pos { out.push(value.clone()) }', '        if i != pos { out.push(value.clone()) }'),
    ('f32_trunc_i32', 'lists/controls.blood',
     '    let t = if d < 0.0 { -((-d).floor()) } else { d.floor() }', '    let t = if d < 0.0 { -((-d).floor()) } else { d.ceil() }'),
    ('floor_f32_i32', 'lists/controls.blood',
     'pub fn floor_f32_i32(v: f32) -> i32 {\n    let d = v.to_f64().floor()', 'pub fn floor_f32_i32(v: f32) -> i32 {\n    let d = v.to_f64().ceil()'),
    ('list_cell_text', 'lists/controls.blood',
     '        is_wide: false', '        is_wide: true'),
    ('list_cell_positioned', 'lists/controls.blood',
     '    c.image_x = x\n    c.image_y = y\n    c\n}\n\npub fn list_cell_image', '    c.image_x = y\n    c.image_y = x\n    c\n}\n\npub fn list_cell_image'),
    ('list_cell_image', 'lists/controls.blood',
     '    let c = list_cell_text("", r, g, b, a, 0)', '    let c = list_cell_text("", r, g, b, a, 1)'),
    ('list_data_new', 'lists/controls.blood',
     '        row: -1', '        row: -2'),
    ('list_data_add_column', 'lists/controls.blood',
     'pub fn list_data_add_column(mut d: ListDataCtl, width: i32, flag: bool, flag2: bool) -> bool {\n    d.columns.push(ListColumn {\n        index: d.column_count\n        cells: []\n        width\n        enabled: true\n        field019: flag', 'pub fn list_data_add_column(mut d: ListDataCtl, width: i32, flag: bool, flag2: bool) -> bool {\n    d.columns.push(ListColumn {\n        index: d.column_count\n        cells: []\n        width\n        enabled: true\n        field019: !flag'),
    ('list_data_add_hidden_column', 'lists/controls.blood',
     '        enabled: false', '        enabled: true'),
    ('list_data_add_icon_column', 'lists/controls.blood',
     '        field019: false', '        field019: true'),
    ('list_data_select_active_column', 'lists/controls.blood',
     '        d.active_column = index', '        d.active_column = 0'),
    ('list_data_append_cell', 'lists/controls.blood',
     '        d.columns[index.to_u64()].cells.push(list_cell_text(text, r, g, b, a, value))', '        d.columns[index.to_u64()].cells.push(list_cell_text(text, r, g, b, a, value + 1))'),
    ('list_data_append_positioned_cell', 'lists/controls.blood',
     '        d.columns[index.to_u64()].cells.push(list_cell_positioned(text, x, y, r, g, b, a, value))', '        d.columns[index.to_u64()].cells.push(list_cell_positioned(text, y, x, r, g, b, a, value))'),
    ('list_data_append_image_cell', 'lists/controls.blood',
     '        d.columns[index.to_u64()].cells.push(list_cell_image(texture, w, h, x, y, r, g, b, a))', '        d.columns[index.to_u64()].cells.push(list_cell_image(texture + 1, w, h, x, y, r, g, b, a))'),
    ('list_data_set_cell', 'lists/controls.blood',
     '            if cell.wide != text { d.columns[col].cells[ru].wide = text.clone() }', '            if cell.wide == text { d.columns[col].cells[ru].wide = text.clone() }'),
    ('list_data_set_positioned_cell', 'lists/controls.blood',
     '            if d.columns[col].cells[ru].narrow != text { d.columns[col].cells[ru].narrow = text.clone() }', '            if d.columns[col].cells[ru].narrow == text { d.columns[col].cells[ru].narrow = text.clone() }'),
    ('list_data_set_image_cell', 'lists/controls.blood',
     '            d.columns[col].cells[ru].texture = texture', '            d.columns[col].cells[ru].texture = 0'),
    ('list_data_clear_rows', 'lists/controls.blood',
     'pub fn list_data_clear_rows(mut d: ListDataCtl) -> bool {\n    let i = 0u64\n    while i < d.columns.len() {', 'pub fn list_data_clear_rows(mut d: ListDataCtl) -> bool {\n    let i = 0u64\n    while i < 1 {'),
    ('list_data_set_row_highlight', 'lists/controls.blood',
     '    let ci = 0i32', '    let ci = 1i32'),
    ('list_data_clear_cell', 'lists/controls.blood',
     '            d.columns[col].cells[ru].texture = 0', '            d.columns[col].cells[ru].texture = 1'),
    ('list_data_clear_row', 'lists/controls.blood',
     '        let _ = list_data_clear_cell(mut d, i, row)', '        let _ = list_data_clear_cell(mut d, i, row - 1)'),
    ('list_data_copy_cell', 'lists/controls.blood',
     '            d.columns[col].cells[ru].narrow = src.narrow.clone()', '            d.columns[col].cells[ru].narrow = ""'),
    ('list_data_copy_row', 'lists/controls.blood',
     '        let _ = list_data_copy_cell(mut d, i, to, i, from)', '        let _ = list_data_copy_cell(mut d, i, from, i, to)'),
    ('list_data_move_row', 'lists/controls.blood',
     '        let _ = list_data_clear_cell(mut d, i, from)', '        let _ = list_data_clear_cell(mut d, i, to)'),
    ('list_data_insert_cell', 'lists/controls.blood',
     '            d.columns[col].cells = cells_insert_at(cells, row.to_u64(), list_cell_text(text, r, g, b, a, 0))', '            d.columns[col].cells = cells_insert_at(cells, row.to_u64(), list_cell_text(text, r, g, b, a, 1))'),
    ('list_data_row_count', 'lists/controls.blood',
     'pub fn list_data_row_count(d: ListDataCtl) -> i32 {\n    if d.columns.len() == 0 { return 0 }\n    d.columns[0].cells.len().to_i32()\n}', 'pub fn list_data_row_count(d: ListDataCtl) -> i32 {\n    if d.columns.len() == 0 { return 0 }\n    0\n}'),
    ('list_data_element_count', 'lists/controls.blood',
     'pub fn list_data_element_count(d: ListDataCtl) -> i32 {\n    if d.columns.len() == 0 { return 0 }\n    d.columns[0].cells.len().to_i32()\n}', 'pub fn list_data_element_count(d: ListDataCtl) -> i32 {\n    if d.columns.len() == 0 { return 0 }\n    0\n}'),
    ('list_data_get_selected_string', 'lists/controls.blood',
     '        if d.row >= 0 && d.row.to_u64() < d.columns[col].cells.len() {', '        if d.row < 0 && d.row.to_u64() < d.columns[col].cells.len() {'),
    ('list_data_get_wide_cell', 'lists/controls.blood',
     '            return d.columns[col].cells[row.to_u64()].wide.clone()', '            return ""'),
    ('list_data_get_cell_color', 'lists/controls.blood',
     '    [0.0, 0.0, 0.0, 0.0]', '    [1.0, 0.0, 0.0, 0.0]'),
    ('list_data_is_image_cell', 'lists/controls.blood',
     '            return d.columns[cu].cells[row.to_u64()].is_image', '            return false'),
    ('list_data_get_cell_image_x', 'lists/controls.blood',
     '            return d.columns[cu].cells[row.to_u64()].image_x', '            return 0.0'),
    ('list_data_get_cell_field064', 'lists/controls.blood',
     '            return d.columns[cu].cells[row.to_u64()].field064', '            return 0'),
    ('list_data_get_cell_field068', 'lists/controls.blood',
     '    1', '    2'),
    ('list_data_get_character_element', 'lists/controls.blood',
     '    if d.active_column < 0 || d.active_column.to_u64() >= d.columns.len() { return 0 }', '    if d.active_column < 0 || d.active_column.to_u64() < d.columns.len() { return 0 }'),
    ('list_data_activate_selection', 'lists/controls.blood',
     '    if d.row != 0 { return false }', '    if d.row != 0 { return true }'),
    ('list_data_update_selection', 'lists/controls.blood',
     '    if d.row >= list_data_element_count(d) { d.row = 0 }', '    if d.row >= list_data_element_count(d) { d.row = 1 }'),
    ('list_data_select_row', 'lists/controls.blood',
     '    let emit = (row != d.row || !d.field023) && notify', '    let emit = (row == d.row || !d.field023) && notify'),
    ('list_node_new', 'lists/controls.blood',
     '        first_row: 0', '        first_row: 1'),
    ('list_node_ensure_selection_visible', 'lists/controls.blood',
     'pub fn list_node_ensure_selection_visible(mut lab: Lab, mut n: ListCtl, mut d: ListDataCtl, bounds: Rect, st: NodeState) -> bool {\n    n.width = bounds.w', 'pub fn list_node_ensure_selection_visible(mut lab: Lab, mut n: ListCtl, mut d: ListDataCtl, bounds: Rect, st: NodeState) -> bool {\n    n.width = 0.0'),
    ('list_node_select_previous', 'lists/controls.blood',
     '    if row > 0 {', '    if row > 1 {'),
    ('list_node_select_next', 'lists/controls.blood',
     '    if row >= list_data_element_count(d) - 1 { return true }', '    if row < list_data_element_count(d) - 1 { return true }'),
    ('list_node_advance_visible_page', 'lists/controls.blood',
     '    let next = n.first_row + n.visible_rows', '    let next = n.first_row + n.visible_rows + 1'),
    ('list_node_scroll_down_one', 'lists/controls.blood',
     '    let limit = n.row_count - n.visible_rows\n    n.first_row += 1', '    let limit = n.row_count - n.visible_rows\n    n.first_row += 2'),
    ('list_node_update_self', 'lists/controls.blood',
     '    n.field058 += delta', '    n.field058 += 0.0'),
    ('abs_f32', 'lists/controls.blood',
     '    if v < 0.0 { -v } else { v }', '    if v < 0.0 { v } else { v }'),
    ('list_node_e1', 'lists/controls.blood',
     '    if first == 6 { let _ = list_node_select_previous(mut lab, mut n, mut d); return false }', '    if first == 6 { let _ = list_node_select_previous(mut lab, mut n, mut d); return true }'),
    ('list_node_e2', 'lists/controls.blood',
     '    if first != 1 && first != 21 { return true }', '    if first == 1 && first != 21 { return true }'),
    ('list_node_e3', 'lists/controls.blood',
     'pub fn list_node_e3(mut lab: Lab, mut n: ListCtl, mut d: ListDataCtl, bounds: Rect, st: NodeState, first: i32) -> bool {\n    n.field074 = false\n    n.field07c = false\n    n.field080 = -1', 'pub fn list_node_e3(mut lab: Lab, mut n: ListCtl, mut d: ListDataCtl, bounds: Rect, st: NodeState, first: i32) -> bool {\n    n.field074 = true\n    n.field07c = false\n    n.field080 = -1'),
]


def compile_oracle(work: pathlib.Path) -> pathlib.Path:
    exe = work / "d9-oracle"
    if exe.exists():
        return exe
    sources = [str(ORACLE_SRC)]
    sources += [str(BFMEME / f) for f in BFMEME_SOURCES]
    sources += [str(REPO / "Code/BF2/Menu" / f) for f in MENU_SOURCES]
    cmd = [
        "g++", "-std=c++17", "-O1", "-fpermissive", "-w",
        "-ffunction-sections", "-fdata-sections",
        "-DDEDICATED=0", "-DBF2_NATIVE_X87=1", "-D__fastcall=",
        "-D__int64=long long", "-D_stricmp=strcasecmp",
        "-include", str(REPO / "Code/BF2/Core/BuildConfig.h"),
        "-I", str(REPO / "Code/BF2"),
        *sources,
        "-Wl,--gc-sections",
        "-o", str(exe),
    ]
    subprocess.run(cmd, check=True)
    return exe


def prepare_workspace(work: pathlib.Path, src_dir: pathlib.Path) -> pathlib.Path:
    ws = work / "ws"
    if ws.exists():
        shutil.rmtree(ws)
    (ws / "pkg").mkdir(parents=True)
    shutil.copytree(src_dir, ws / "pkg/menu")
    shutil.copy(REPO / "blood/workspace.blood", ws / "workspace.blood")
    (ws / "pkg/menu/main.blood").write_text(
        "namespace menu\n\n"
        "pub fn main() needs { std.sys.Env, std.sys.Fs, std.sys.Stdio } fails { std.sys.IoError } {\n"
        "    run_lists_main()?\n"
        "}\n"
    )
    return ws


def build_blood(ws: pathlib.Path, out_bin: pathlib.Path) -> pathlib.Path:
    blood = os.environ.get("BLOOD")
    if not blood:
        raise SystemExit("set BLOOD to the blood compiler path")
    cache = os.environ.get("XDG_CACHE_HOME", "/tmp/blood-cache-bef2c19c")
    env = dict(os.environ)
    env["XDG_CACHE_HOME"] = cache
    r = subprocess.run([blood, "build", "menu.main", "-o", str(out_bin)], cwd=str(ws), env=env,
                       capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit("blood build failed")
    return out_bin


NUM_RE = re.compile(r"(?<![A-Za-z0-9_])[-+]?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][+-]?\d+)?")
NAN_RE = re.compile(r"(?<![A-Za-z0-9_])[-+]?(?:nan|inf|infinity)(?![A-Za-z0-9_])", re.I)


def norm_cell(cell: str) -> str:
    def repl(m):
        try:
            v = float(m.group(0))
        except ValueError:
            return m.group(0)
        if v == 0:
            return "0"
        s = f"{v:.3f}".rstrip("0").rstrip(".")
        return s if s not in ("-0", "") else "0"
    cell = NAN_RE.sub("nan", cell)
    return NUM_RE.sub(repl, cell)


def read_rows(path: pathlib.Path):
    rows = []
    for line in path.read_text().splitlines():
        cells = line.split("\t")
        rows.append([norm_cell(c) for c in cells])
    return rows


def diff_rows(a, b, limit=12):
    out = []
    n = max(len(a), len(b))
    for i in range(n):
        ra = a[i] if i < len(a) else None
        rb = b[i] if i < len(b) else None
        if ra is None or rb is None:
            out.append(f"row {i}: missing line\n  A={ra}\n  B={rb}")
            continue
        if ra != rb:
            if len(ra) != len(rb):
                out.append(f"row {i}: column count {len(ra)} vs {len(rb)}\n  A={ra}\n  B={rb}")
            else:
                for j, (ca, cb) in enumerate(zip(ra, rb)):
                    if ca != cb:
                        out.append(f"row {i} op={ra[1]} col {j}: A={ca!r} B={cb!r}")
                        break
        if len(out) >= limit:
            break
    return out


def run_pair(oracle, runner, script: pathlib.Path, work: pathlib.Path, tag: str):
    a = work / f"{tag}-cpp.tsv"
    b = work / f"{tag}-blood.tsv"
    subprocess.run([str(oracle), str(script), str(a)], check=True, timeout=10)
    subprocess.run([str(runner), str(script), str(b)], check=True, timeout=10)
    return read_rows(a), read_rows(b)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--work", default=str(pathlib.Path(tempfile.gettempdir()) / "d9-compare-work"))
    ap.add_argument("--oracle", default="")
    ap.add_argument("--no-mutations", action="store_true")
    ap.add_argument("--keep", action="store_true")
    args = ap.parse_args()
    work = pathlib.Path(args.work)
    work.mkdir(parents=True, exist_ok=True)
    script = work / "script.txt"
    script.write_text(SCRIPT.strip() + "\n")

    oracle = pathlib.Path(args.oracle) if args.oracle else compile_oracle(work)
    src_dir = REPO / "blood/pkg/menu"
    ws = prepare_workspace(work, src_dir)
    runner = build_blood(ws, work / "lists-runner")
    cpp_rows, blood_rows = run_pair(oracle, runner, script, work, "base")
    diffs = diff_rows(cpp_rows, blood_rows)
    if diffs:
        print(f"PARITY FAIL: {len(diffs)}+ differences")
        for d in diffs:
            print(d)
        return 1
    print(f"PARITY OK: {len(cpp_rows)} rows, 0 differences")
    if args.no_mutations:
        return 0

    missed = []
    for name, rel, old, new in MUTATIONS:
        mut_dir = work / "mut"
        if mut_dir.exists():
            shutil.rmtree(mut_dir)
        mut_src = mut_dir / "pkg/menu"
        shutil.copytree(src_dir, mut_src)
        target = mut_src / rel
        text = target.read_text()
        if old not in text:
            print(f"MUTATION {name}: pattern missing in {rel}")
            missed.append(name)
            continue
        target.write_text(text.replace(old, new, 1))
        mws = prepare_workspace(mut_dir, mut_src)
        mrunner = build_blood(mws, mut_dir / "lists-runner")
        try:
            _, mrows = run_pair(oracle, mrunner, script, work, "mut-" + name)
        except subprocess.CalledProcessError:
            print(f"MUTATION {name}: caught (runner failed)", flush=True)
            continue
        except subprocess.TimeoutExpired:
            print(f"MUTATION {name}: caught (runner timed out)", flush=True)
            continue
        if diff_rows(cpp_rows, mrows, limit=1):
            print(f"MUTATION {name}: caught", flush=True)
        else:
            print(f"MUTATION {name}: MISSED", flush=True)
            missed.append(name)
    if missed:
        print(f"MUTATIONS FAILED: {missed}")
        return 1
    print(f"MUTATIONS OK: {len(MUTATIONS)}/{len(MUTATIONS)} caught")
    return 0


if __name__ == "__main__":
    sys.exit(main())
