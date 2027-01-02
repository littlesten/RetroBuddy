# tools/packjs.py: puts browser/*.js into a header, so they travel inside the program
import json, sys
o = open(sys.argv[1], 'w', encoding='utf8')
for n, f in (('MAIN_JS', 'main.js'), ('PRELOAD_JS', 'preload.js'), ('BARS_JS', 'bars.js'), ('PACKAGE_JSON', 'package.json')):
    o.write('static const char %s[] =\n' % n + ''.join('  ' + json.dumps(l, ensure_ascii=True).replace('\\u', '\\\\u') + '\n' for l in open('browser/' + f, encoding='utf8').read().splitlines(True)) + ';\n')
