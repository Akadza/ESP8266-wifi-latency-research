#!/usr/bin/env python3
"""Regenerate tables and publication figures from the public timing-only archive."""
import csv,gzip,collections,math
from pathlib import Path
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter
ROOT=Path(__file__).resolve().parents[1]
P=ROOT/'data/processed'; F=ROOT/'figures';F.mkdir(exist_ok=True)
groups=collections.defaultdict(list)
with gzip.open(P/'http-measurements.csv.gz','rt') as f:
    for r in csv.DictReader(f):groups[r['run']].append(r)
def arr(r):return np.array([int(x['total_us']) for x in r])/1000
def summary(k,rows):
    a=arr(rows); c=[int(x['connect_us'])/1000 for x in rows if x['connect_us']]
    return dict(run=k,requests=len(a),http_200=sum(x['http_status']=='200' for x in rows),
                median_ms=f'{np.percentile(a,50):.6f}',p95_ms=f'{np.percentile(a,95):.6f}',
                p99_ms=f'{np.percentile(a,99):.6f}',p99_9_ms=f'{np.percentile(a,99.9):.6f}',
                max_ms=f'{max(a):.6f}',over50=int(sum(a>50)),over100=int(sum(a>100)),
                over1000=int(sum(a>1000)),max_connect_ms=f'{max(c):.6f}' if c else '')
ss=[summary(k,r) for k,r in sorted(groups.items())]
with (P/'all-http-runs.csv').open('w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=ss[0]);w.writeheader();w.writerows(ss)
# independently cross-check the pre-existing selected cohort, mapping its P30 alias
for r in csv.DictReader((P/'http-benchmarks.csv').open()):
    k=r['test'].replace('M67-WPA-R1-START-P30','M67-WPA-R1-P30')
    q=summary(k,groups[k])
    for a,b in [('requests','requests'),('http_200','http_200'),('median_total_ms','median_ms'),('p95_total_ms','p95_ms'),('p99_total_ms','p99_ms'),('p99_9_total_ms','p99_9_ms'),('max_total_ms','max_ms'),('total_over_50_ms','over50'),('total_over_100_ms','over100'),('total_over_1000_ms','over1000'),('max_connect_ms','max_connect_ms')]:
        assert math.isclose(float(r[a]),float(q[b]),abs_tol=1.1e-6),(k,a,r[a],q[b])
print(f'Validated 22 published summaries; raw timing-only cohort: {len(ss)} logs, {sum(x["requests"] for x in ss)} requests.')
plt.rcParams.update({'font.family':'DejaVu Sans','font.size':10,'axes.spines.top':False,'axes.spines.right':False,'axes.labelcolor':'#253449','xtick.color':'#34465b','ytick.color':'#34465b','axes.titleweight':'bold','axes.titlelocation':'left','svg.hashsalt':'esp8266-latency-v02','svg.fonttype':'none','figure.facecolor':'white','savefig.facecolor':'white'})
def save(fig,name):
    fig.savefig(F/(name+'.svg'),bbox_inches='tight',metadata={'Date':None});plt.close(fig)
def grid(ax,axis='y'):
    ax.grid(axis=axis,color='#dbe4ed',linewidth=.75);ax.set_axisbelow(True)
def label(k):
    return k.replace('-WPA-',' ').replace('-WAIT210-A10000','').replace('-FULL',' FULL').replace('-R',' R')
longs=[(k,arr(r)) for k,r in sorted(groups.items()) if k.endswith('A10000')]
# Quantile range with distinct tails; no misleading connected time series.
fig,ax=plt.subplots(figsize=(11,6)); y=np.arange(len(longs))
for j,(k,a) in enumerate(longs):
    v=np.percentile(a,[50,95,99,99.9]);ax.hlines(j,v[0],max(a),color='#c7d7e3',lw=2)
    ax.scatter(v,[j]*4,c=['#087e83','#4b91ba','#275d9b','#de8531'],s=[50,34,40,44],zorder=3)
    ax.scatter(max(a),j,marker='D',c='#9e3449',s=30,zorder=3)
    ax.text(max(a)*1.10,j,f'{max(a):,.0f}',va='center',fontsize=8,color='#9e3449')
ax.set_yticks(y,[label(k) for k,a in longs]);ax.invert_yaxis();ax.set_xscale('log');ax.set_xlim(12,4200);grid(ax,'x');ax.set_xlabel('HTTP total duration (ms, logarithmic scale)')
ax.set_title('The latency distribution is stable at p99, not at the maximum',fontsize=15,pad=14)
for name,c,m in [('Median','#087e83','o'),('p95','#4b91ba','o'),('p99','#275d9b','o'),('p99.9','#de8531','o'),('Maximum','#9e3449','D')]:ax.scatter([],[],label=name,c=c,marker=m)
ax.legend(ncol=5,loc='lower center',bbox_to_anchor=(.5,-.22),frameon=False);save(fig,'http-p99')
fig,ax=plt.subplots(figsize=(11,5.5));counts=np.array([[sum((a>50)&(a<=100)),sum((a>100)&(a<=1000)),sum(a>1000)] for _,a in longs]);left=np.zeros(len(longs))
for i,(c,n) in enumerate(zip(['#5b98b3','#e0a044','#9e3449'],['50–100 ms','100–1,000 ms','>1,000 ms'])):
    ax.barh(y,counts[:,i],left=left,color=c,label=n,height=.62);left+=counts[:,i]
for j,n in enumerate(left):ax.text(n+.8,j,str(int(n)),va='center',color='#253449')
ax.set_yticks(y,[label(k) for k,a in longs]);ax.invert_yaxis();ax.set_xlim(0,max(left)+8);grid(ax,'x');ax.set_xlabel('Requests exceeding 50 ms (each run: 10,000)');ax.set_title('Rare latency classes persist across instrumentation revisions',fontsize=15,pad=14);ax.legend(loc='lower center',bbox_to_anchor=(.5,-.19),ncol=3,frameon=False);save(fig,'http-outliers')
fig,axs=plt.subplots(1,2,figsize=(12,5)); selected=['M72-WPA-R2-WAIT210-A10000','M73-WPA-R2-WAIT210-A10000','M75-WPA-R2-WAIT210-A10000','M79-WPA-R1-WAIT210-A10000']
for k,c in zip(selected,['#087e83','#4973ad','#b17d2b','#a02f55']):
    a=np.sort(arr(groups[k])); n=len(a)
    axs[0].step(a,np.arange(1,n+1)/n*100,where='post',color=c,label=label(k),lw=1.5)
    axs[1].step(a,np.maximum(n-np.arange(1,n+1),1)/n*100,where='post',color=c,lw=1.5)
    axs[1].scatter(a[-1],100/n,facecolors='white',edgecolors=c,s=26,zorder=4)
axs[0].set(xlim=(10,55),ylim=(0,100),xlabel='HTTP total (ms)',ylabel='Empirical cumulative probability (%)',title='A  |  Bulk timing')
axs[1].set(xscale='log',yscale='log',xlim=(20,3000),ylim=(.008,100),xlabel='HTTP total (ms)',ylabel='Fraction exceeding duration (%)',title='B  |  Rare latency tail')
for ax in axs:grid(ax);ax.axvline(50,color='#8998a8',ls='--',lw=.8);ax.axvline(100,color='#8998a8',ls=':',lw=.8)
axs[0].legend(loc='lower right',frameon=False);axs[1].text(.02,.02,'Open marker: maximum; survival is zero at and beyond it.',transform=axs[1].transAxes,fontsize=7.5,color='#596a7a')
fig.suptitle('Empirical distributions from 40,000 original request timings',fontsize=16,fontweight='bold',x=.05,ha='left');fig.subplots_adjust(wspace=.35,top=.83);save(fig,'latency-distributions')
phy=list(csv.DictReader((P/'phy-udp-tests.csv').open()))
events=collections.defaultdict(list)
for row in csv.DictReader((P/'phy-events.csv').open()):events[row['run']].append(row)
for r in phy:
    e=events[r['run']]
    assert len(e)==int(r['expected']) and sum(int(x['udp_observed']) for x in e)==int(r['received'])
    assert sorted(int(x['index']) for x in e)==list(range(1,len(e)+1))
    for k in ('mac_start','mac_success','ack_timeout','cts_timeout'):
        assert sum(int(x[k]) for x in e)==int(r[k]),(r['run'],k)
print('Verified all 14 PHY summaries against 6,000 public interval records.')
y=np.arange(len(phy));loss=[int(r['expected'])-int(r['received']) for r in phy]
fig,axs=plt.subplots(1,2,figsize=(12,7),sharey=True,gridspec_kw={'width_ratios':[1,1.3]})
labels=[f"{r['run']} · {r['phy']} {r['rate_mbps']} · {r['power_dbm']} dBm" for r in phy]
for ax in axs:grid(ax,'x');ax.invert_yaxis() if ax is axs[0] else None
colors=['#087e83' if r['run']=='52b' else '#d18445' if r['run']=='52d' else '#7396ad' for r in phy]
axs[0].barh(y,[100*l/int(r['expected']) for l,r in zip(loss,phy)],color=colors,height=.58)
for j,r in enumerate(phy):axs[0].text(100*loss[j]/int(r['expected'])+.15,j,f"{r['received']}/{r['expected']}",va='center',fontsize=8)
axs[0].set_yticks(y,labels);axs[0].set_xlim(0,11);axs[0].set_xlabel('UDP reply loss (%)');axs[0].set_title('A  |  Delivery')
axs[1].barh(y,[int(r['ack_timeout']) for r in phy],color=colors,height=.58);axs[1].set_xlabel('ACK timeout events (interval sums)');axs[1].set_title('B  |  MAC activity (not a loss rate)')
fig.suptitle('PHY, fixed-rate and power experiments 50–52',fontsize=16,fontweight='bold');fig.subplots_adjust(wspace=.15,top=.91);save(fig,'phy-delivery')
cases=list(csv.DictReader((P/'m79-beacon-cases.csv').open()))
fig,axs=plt.subplots(1,2,figsize=(11,4.8),sharey=True)
yy=np.arange(len(cases))
for ax in axs:grid(ax,'x')
axs[0].barh(yy,[float(r['enable_to_start_ms']) for r in cases],color='#4b91ba',height=.5)
axs[0].set_yticks(yy,[f"Request {r['request']}" for r in cases]);axs[0].invert_yaxis();axs[0].set(xlabel='Milliseconds',title='A  |  Enable → TCP TX start')
axs[1].barh(yy,[float(r['beacon_success_to_start_us']) for r in cases],color='#e0a044',height=.5)
axs[1].set(xlabel='Microseconds',title='B  |  Beacon completion → TCP TX start')
for ax,key in zip(axs,['enable_to_start_ms','beacon_success_to_start_us']):
    for j,r in enumerate(cases):ax.text(float(r[key])*1.015,j,r[key],va='center',fontsize=8)
    ax.set_xlim(0,max(float(r[key]) for r in cases)*1.25)
fig.suptitle('Six M79 waits ended shortly after beacon completion',fontsize=15,fontweight='bold',x=.05,ha='left');fig.subplots_adjust(top=.8,wspace=.2);save(fig,'beacon-timing')
