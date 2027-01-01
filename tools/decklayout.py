#!/usr/bin/env python3
"""Writes steamart/deck_layout.vdf: a plain gamepad layout for the Steam Deck whose back buttons send the keys RetroBuddy listens for."""
import os
def out(n, d=0):
    s = ''; t = '\t' * d
    for k, v in n:
        s += f'{t}"{k}"\t\t"{v}"\n' if isinstance(v, str) else f'{t}"{k}"\n{t}{{\n{out(v, d + 1)}{t}}}\n'
    return s
def bind(name, what): return (name, [('activators', [('Full_Press', [('bindings', [('binding', what)])])]), ('disabled_activators', [])])
pad = lambda n, b: bind(n, f'xinput_button {b}, , ')
def group(i, mode, inputs, settings=()): return ('group', [('id', str(i)), ('mode', mode), ('name', ''), ('description', ''), ('inputs', inputs)] + ([('settings', list(settings))] if settings else []))
key = lambda n, k, t: bind(n, f'key_press {k}, {t}, , ')
title, about = 'RetroBuddy', 'A normal gamepad, plus the back buttons: L4 pause menu, R4 fast-forward, L5 rewind, R5 quick save.'
root = [('controller_mappings', [('version', '3'), ('revision', '1'), ('title', title), ('description', about), ('creator', '0'), ('progenitor', ''), ('url', 'template://retrobuddy_controller_steamdeck.vdf'), ('export_type', 'template'), ('controller_type', 'controller_neptune'), ('controller_caps', '23117823'), ('major_revision', '0'), ('minor_revision', '0'), ('Timestamp', '1'),
  ('actions', [('Default', [('title', title), ('legacy_set', '1')])]), ('action_layers', []), ('localization', [('english', [('title', title), ('description', about)])]),
  group(0, 'four_buttons', [pad('button_a', 'A'), pad('button_b', 'B'), pad('button_x', 'X'), pad('button_y', 'Y')]),
  group(1, 'dpad', [pad('dpad_north', 'DPAD_UP'), pad('dpad_south', 'DPAD_DOWN'), pad('dpad_east', 'DPAD_RIGHT'), pad('dpad_west', 'DPAD_LEFT')]),
  group(2, 'absolute_mouse', [bind('click', 'mouse_button RIGHT, , ')]), group(3, 'absolute_mouse', [bind('click', 'mouse_button LEFT, , ')]),
  group(4, 'joystick_move', [pad('click', 'JOYSTICK_LEFT')]), group(5, 'trigger', [], [('output_trigger', '1')]), group(6, 'trigger', [], [('output_trigger', '2')]), group(7, 'joystick_move', [pad('click', 'JOYSTICK_RIGHT')]),
  group(8, 'switches', [pad('button_escape', 'START'), pad('button_menu', 'SELECT'), pad('left_bumper', 'SHOULDER_LEFT'), pad('right_bumper', 'SHOULDER_RIGHT'), key('button_back_left_upper', 'F6', 'Pause menu'), key('button_back_right_upper', 'F7', 'Fast-forward'), key('button_back_left', 'F9', 'Rewind'), key('button_back_right', 'F10', 'Quick save')]),
  ('preset', [('id', '0'), ('name', 'Default'), ('group_source_bindings', [('8', 'switch active'), ('0', 'button_diamond active'), ('2', 'left_trackpad active'), ('3', 'right_trackpad active'), ('4', 'joystick active'), ('5', 'left_trigger active'), ('6', 'right_trigger active'), ('7', 'right_joystick active'), ('1', 'dpad active')])]),
  ('settings', [('left_trackpad_mode', '0'), ('right_trackpad_mode', '0')])])]
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../steamart/deck_layout.vdf'), 'w').write(out(root))
