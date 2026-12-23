"""Split one t33_binoracle MUTATIONS line (openimp #1790): file|from|to, or file|from ==> to when the C text
contains a '|' (|, |=, ||).  A line with more than one '|' after the file name and no ' ==> ' is ambiguous: refused."""
SEP = ' ==> '


def split(line):
    f, sep, rest = line.partition('|')
    if not sep or not f.endswith(('.h', '.c')):     # .c: a kernel-only driver file built against kshim (t32-privk)
        raise ValueError('mutation line without <header>|: %r' % line)
    if SEP in rest:
        a, _, b = rest.partition(SEP)
        if SEP in b:
            raise ValueError("mutation line with two '%s': %r" % (SEP.strip(), line))
        return f, a, b
    if rest.count('|') != 1:
        raise ValueError("ambiguous mutation line (a '|' in the C text): write <header>|<from>%s<to>: %r" % (SEP, line))
    a, _, b = rest.partition('|')
    return f, a, b
