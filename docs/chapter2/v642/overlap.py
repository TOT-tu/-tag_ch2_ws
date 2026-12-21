from compare import points,rtf,Path
import sys
a,b=[points(Path('runs')/n/'episode') for n in sys.argv[1:]]
lo=max(a[0][0],b[0][0])
hi=min(a[-1][0],b[-1][0])
assert hi>lo
print('overlap_s',(hi-lo)*1e-9,'rtf',*[rtf([x for x in seq if lo<=x[0]<=hi]) for seq in (a,b)])
