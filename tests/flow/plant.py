"""plant.py FILE FIND PUT: replace every FIND by PUT (<end> = append) for a planted fault; fails when nothing changed"""
import sys
f, a, b = sys.argv[1:4]; s = open(f, encoding='latin1').read(); n = s + '\n' + b + '\n' if a == '<end>' else s.replace(a, b)
if n == s: sys.exit(1)
open(f, 'w', encoding='latin1').write(n)
