import sys, ast, re, os, runpy
LOG = os.environ.get('MUT_LOG', '/dev/null')
def _log(kind, a, tag):
    with open(LOG, 'a') as f:
        f.write('[%s] %s :: %s %r\n' % (os.environ.get('MUT_TAG',''), sys.argv[0], kind, str(a)[:100]))
def _rep(s, a, b, *r):
    out = s.replace(a, b, *r)
    if isinstance(s, str) and out == s and a != b:
        _log('str.replace-noop', a, '')
    return out
class T(ast.NodeTransformer):
    def visit_Call(self, n):
        self.generic_visit(n)
        if isinstance(n.func, ast.Attribute) and n.func.attr == 'replace' and len(n.args) >= 2:
            return ast.copy_location(ast.Call(ast.Name('_rep', ast.Load()), [n.func.value] + n.args, n.keywords), n)
        return n
for _n in ():  # re.sub noop logging off: comment strippers are no-ops by design
    _o = getattr(re, _n)
    def _w(p, r, s, *a, _o=_o, **k):
        out = _o(p, r, s, *a, **k)
        if isinstance(s, str) and out == s: _log('re.sub-noop', p, '')
        return out
    setattr(re, _n, _w)
script = sys.argv[1]; sys.argv = sys.argv[1:]
src = open(script).read()
tree = T().visit(ast.parse(src, script)); ast.fix_missing_locations(tree)
sys.path.insert(0, os.path.dirname(os.path.abspath(script)))
g = {'__name__': '__main__', '__file__': script, '_rep': _rep}
exec(compile(tree, script, 'exec'), g)
