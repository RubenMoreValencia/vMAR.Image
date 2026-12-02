#!/usr/bin/env python3
"""Independent scalar Python oracle (no machine learning)."""
import csv,math,subprocess,sys,io

def expected(s,t):
    def pixel(r,c,ch):
        if t==0:return 1.
        if t==1:return c/(s-1)
        if t==2:return r/(s-1)
        if t==3:return float((r+c)%2)
        if t==4:return ((13*r+7*c+51*ch+3*r*c)%256)/255.
        return (ch+1)/4
    out=[]; rgb=[]; b=s//4
    for br in range(4):
        for bc in range(4):
            arr=[[[pixel(r,c,ch) for ch in range(3)] for c in range(bc*b,(bc+1)*b)] for r in range(br*b,(br+1)*b)]
            y=[[math.fsum(x)/3 for x in row] for row in arr]
            flat=[v for row in y for v in row]; mu=math.fsum(flat)/len(flat)
            out.extend([mu,math.sqrt(math.fsum((v-mu)**2 for v in flat)/len(flat)),math.fsum(abs(row[i+1]-row[i]) for row in y for i in range(b-1))/(b*(b-1)),math.fsum(abs(y[i+1][j]-y[i][j]) for i in range(b-1) for j in range(b))/(b*(b-1))])
            rgb.extend(math.fsum(x[ch] for row in arr for x in row)/(b*b) for ch in range(3))
    return out+rgb

def main():
    proc=subprocess.run([sys.argv[1]],text=True,check=True,capture_output=True)
    data=list(csv.DictReader(io.StringIO(proc.stdout))); cache={(s,t):expected(s,t) for s in (16,32,128) for t in range(6)}
    seen=set(); worst=0
    for r in data:
        s,t,i=map(int,(r['side'],r['pattern'],r['index'])); k=(s,t,i)
        assert k not in seen and 1<=i<=112;seen.add(k)
        error=abs(float(r['value'])-cache[s,t][i-1]);assert error<=2e-12,k;worst=max(worst,error)
    assert len(seen)==2016
    print(f'O3 independent Python-C23 oracle PASS: comparisons={len(seen)} max_abs={worst:.3g}')
if __name__=='__main__':main()
