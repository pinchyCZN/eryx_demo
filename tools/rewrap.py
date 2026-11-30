"""Re-wrap, at 72 columns, the prose paragraphs of RFC-style docs that
have a line over 72 - and only those.

    py -3.10 tools/rewrap.py FILE [FILE ...]

A paragraph is a run of 3-space body lines, or a '   o ' bullet and its
5-space continuation lines. Tables (+, |), preformatted blocks (4+
spaces) and paragraphs that already fit are left byte for byte. This is
the scoped alternative to tools/asciify.py --fix, which with no path
rewraps every document to 80 columns.
"""
import re
import sys
import textwrap


def prose(line):
    return re.match(r'   (o )?[^ |+]', line) and not re.match(r'    ', line)


def rewrap(path):
    s = open(path, newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    lines = s.replace('\r\n', '\n').split('\n')
    out, i, n = [], 0, 0
    while i < len(lines):
        line = lines[i]
        if not prose(line):
            out.append(line)
            i += 1
            continue
        bullet = line.startswith('   o ')
        cont = '     ' if bullet else '   '
        j = i + 1
        while (j < len(lines) and lines[j].startswith(cont)
               and not lines[j].startswith(cont + ' ') and lines[j].strip()
               and not lines[j].startswith('   o ')
               and not lines[j].lstrip().startswith(('|', '+'))):
            j += 1
        para = lines[i:j]
        if any(len(x) > 72 for x in para):
            words = ' '.join(x.strip() for x in para)
            if bullet:
                words = words[2:]
            out += textwrap.wrap(words, 72,
                                 initial_indent='   o ' if bullet else '   ',
                                 subsequent_indent=cont,
                                 break_long_words=False,
                                 break_on_hyphens=False)
            n += 1
        else:
            out += para
        i = j
    open(path, 'w', newline='').write('\n'.join(out).replace('\n', nl))
    return n


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    for p in argv:
        print('%s: %d paragraph(s) rewrapped' % (p, rewrap(p)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
