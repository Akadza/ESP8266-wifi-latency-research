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
# Consistent publication graphics. All plots use the data above, not hand-drawn values.
from matplotlib.lines import Line2D
from matplotlib.patches import Rectangle
from matplotlib.ticker import FixedLocator
from matplotlib.colors import LinearSegmentedColormap
plt.rcParams.update({
    'font.family':'DejaVu Sans','font.size':10,'font.weight':'normal',
    'axes.spines.top':False,'axes.spines.right':False,'axes.spines.left':False,
    'axes.spines.bottom':True,'axes.edgecolor':'#cbd5df','axes.labelcolor':'#425367',
    'axes.labelsize':10,'xtick.color':'#425367','ytick.color':'#425367',
    'xtick.major.size':0,'ytick.major.size':0,'axes.facecolor':'#f6f8fb',
    'axes.titleweight':'bold','axes.titlelocation':'left','svg.hashsalt':'esp8266-latency-v03',
    'svg.fonttype':'none','figure.facecolor':'white','savefig.facecolor':'white'
})
INK='#142b42'; MUTED='#53677b'; GRID='#dce5ed'; TEAL='#007f83'; BLUE='#325d9e'; GOLD='#b07420'; RED='#b04a58'; GREY='#a5b6c6'
COLORS=[TEAL,BLUE,GOLD,RED]
def heading(fig,number,title,sub,foot):
    fig.text(.055,.965,number,fontsize=9,color=TEAL,fontweight='bold',va='top')
    fig.text(.055,.925,title,fontsize=19,color=INK,fontweight='bold',va='top')
    fig.text(.055,.865,sub,fontsize=10,color=MUTED,va='top')
    fig.text(.055,.035,foot,fontsize=8,color=MUTED,va='bottom')
def save(fig,name):
    fig.savefig(F/(name+'.svg'),metadata={'Date':None})
    # Preview rendering for review when requested; SVG remains the public artifact.
    import os
    if os.environ.get('RESEARCH_PREVIEW_DIR'):
        out=Path(os.environ['RESEARCH_PREVIEW_DIR']);out.mkdir(parents=True,exist_ok=True)
        fig.savefig(out/(name+'.png'),dpi=120)
    plt.close(fig)
def grid(ax,axis='y'):
    ax.grid(axis=axis,color=GRID,linewidth=.8);ax.set_axisbelow(True)
def label(k):
    return k.replace('-WPA-',' ').replace('-WAIT210-A10000','').replace('-FULL',' FULL').replace('-R',' R')
def final(k):return k.startswith('M79-')
longs=[(k,arr(r)) for k,r in sorted(groups.items()) if k.endswith('A10000')]
y=np.arange(len(longs)); labels=[label(k) for k,a in longs]
def rows(ax):
    ax.set_ylim(len(y)-.5,-.5)
    for i,(k,a) in enumerate(longs):
        if final(k):ax.axhspan(i-.47,i+.47,color='#d8efed',zorder=0)
        elif i%2==0:ax.axhspan(i-.47,i+.47,color='#edf2f7',zorder=0)
# 01. Bulk and survival, exact distinct-value empirical distributions.
fig,axs=plt.subplots(1,2,figsize=(12,6.1))
fig.subplots_adjust(left=.085,right=.97,bottom=.26,top=.75,wspace=.31)
selected=['M72-WPA-R2-WAIT210-A10000','M73-WPA-R2-WAIT210-A10000','M75-WPA-R2-WAIT210-A10000','M79-WPA-R1-WAIT210-A10000']
for k,c in zip(selected,COLORS):
    a=arr(groups[k]);v,nc=np.unique(a,return_counts=True);n=len(a);p=np.cumsum(nc)/n*100
    axs[0].step(v,p,where='post',color=c,label=label(k),lw=2.2 if final(k) else 1.65)
    surv=100-p; pos=surv>1e-10
    xx=v[pos]; yy=surv[pos]
    axs[1].step(np.r_[xx,v[-1]],np.r_[yy,yy[-1]],where='post',color=c,lw=2.2 if final(k) else 1.65)
    axs[1].scatter(v[-1],yy[-1],facecolors='white',edgecolors=c,s=32,zorder=4)
axs[0].set(xlim=(12,52),ylim=(0,100),xlabel='Total duration · ms',ylabel='Requests completed by duration · %',title='A   Typical response')
axs[1].set(xscale='log',yscale='log',xlim=(20,3000),ylim=(.008,100),xlabel='Total duration · ms (log scale)',ylabel='Requests exceeding duration · %',title='B   Rare tail')
axs[1].set_xticks([20,50,100,300,1000,3000],[20,50,100,300,'1k','3k'])
axs[1].set_yticks([.01,.1,1,10,100],['0.01','0.1','1','10','100'])
for ax in axs:grid(ax)
for x in [50,100]:axs[1].axvline(x,color=GREY,ls='--',lw=1)
fig.legend(*axs[0].get_legend_handles_labels(),loc='lower center',bbox_to_anchor=(.52,.09),ncol=4,frameon=False)
heading(fig,'FIGURE 01   /   EMPIRICAL DISTRIBUTIONS','Faster typical responses do not guarantee shorter tails','Four selected firmware revisions · 10,000 sequential HTTP requests per run','Open endpoint: observed maximum; survival is zero there and after. Curves are empirical, not fitted.')
save(fig,'latency-distributions')
# 02. Quantiles and maxima with separate scales and highlighted final run.
fig,axs=plt.subplots(1,2,figsize=(12,6.6),sharey=True,gridspec_kw={'width_ratios':[1.45,1]})
fig.subplots_adjust(left=.18,right=.95,top=.76,bottom=.25,wspace=.15)
for ax in axs:rows(ax);grid(ax,'x')
for j,(k,a) in enumerate(longs):
    v=np.percentile(a,[50,95,99]);axs[0].hlines(j,v[0],v[2],color=GREY,lw=2)
    for x,c,m in zip(v,[TEAL,BLUE,RED],['o','s','D']):axs[0].scatter(x,j,color=c,marker=m,s=46,zorder=3)
    q999=np.percentile(a,99.9);axs[1].hlines(j,q999,max(a),color=GREY,lw=1.5)
    axs[1].scatter(q999,j,color=TEAL,s=46,marker='^',zorder=3)
    axs[1].scatter(max(a),j,color=RED,s=55,marker='D')
    axs[1].text(max(a)*1.12,j,f'{max(a):,.0f}',va='center',color=INK,fontsize=8)
axs[0].set_yticks(y,labels);axs[0].set(xlim=(14,48),xlabel='Total duration · ms',title='A   Median, p95 and p99')
axs[1].set(xscale='log',xlim=(45,4300),xlabel='Total duration · ms (log scale)',title='B   p99.9 and maximum')
axs[1].set_xticks([50,100,300,1000,3000],[50,100,300,'1k','3k'])
fig.legend(handles=[Line2D([],[],marker=m,color=c,ls='',label=l) for m,c,l in [('o',TEAL,'Median'),('s',BLUE,'p95'),('D',RED,'p99 / maximum'),('^',TEAL,'p99.9')]],loc='lower center',ncol=4,bbox_to_anchor=(.55,.09),frameon=False)
heading(fig,'FIGURE 02   /   A10000 COMPARISON','The p99 band is narrow; maxima vary by seconds','Ten complete A10000 series · final M79 row shaded','Observed maxima are sample-dependent. Instrumentation and test conditions differ across revisions.')
save(fig,'http-p99')
# 03. Tail counts as a matrix with exact values, plus totals.
fig,ax=plt.subplots(figsize=(11,6.5));fig.subplots_adjust(left=.19,right=.88,top=.73,bottom=.15)
counts=np.array([[sum((a>50)&(a<=100)),sum((a>100)&(a<=1000)),sum(a>1000)] for _,a in longs])
# Color uses a separate linear scale per column; numbers retain actual counts.
for col,base in enumerate([TEAL,GOLD,RED]):
    cmap=LinearSegmentedColormap.from_list('severity',['#edf2f7',base]); mx=max(counts[:,col])
    for j,val in enumerate(counts[:,col]):
        shade=val/max(mx,1)
        ax.add_patch(Rectangle((col-.45,j-.42),.9,.84,facecolor=cmap(shade),edgecolor='white',linewidth=1.5))
        ax.text(col,j,str(val),ha='center',va='center',fontweight='bold',color='white' if shade>.65 else INK)
for j,total in enumerate(counts.sum(axis=1)):ax.text(3,j,str(total),ha='center',va='center',color=INK,fontweight='bold')
ax.set(xlim=(-.5,3.55),ylim=(len(y)-.5,-.5));ax.set_yticks(y,labels)
ax.set_xticks(range(4),['(50, 100] ms','(100, 1,000] ms','> 1,000 ms','Total > 50 ms'])
ax.xaxis.tick_top();ax.spines['bottom'].set_visible(False)
ax.add_patch(Rectangle((-.49,len(y)-1-.48),4.0,.96,edgecolor=TEAL,facecolor='none',lw=2))
heading(fig,'FIGURE 03   /   EXCEEDANCE COUNTS','Rare delays survive each diagnostic revision','Absolute request counts in mutually exclusive duration bands · denominator 10,000 per row','Column shading is normalized within each band. Counts, not colors, determine cross-band comparisons.')
save(fig,'http-outliers')
# 04. PHY sample verification and comparison.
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
fig,axs=plt.subplots(1,2,figsize=(12,7.8),sharey=True,gridspec_kw={'width_ratios':[1.1,1]})
fig.subplots_adjust(left=.28,right=.95,top=.77,bottom=.13,wspace=.25)
yy=np.arange(len(phy)); labels=[f"{r['run']} · {r['phy']} {r['rate_mbps']} · {r['power_dbm']} dBm" for r in phy]
for ax in axs:
    grid(ax,'x');ax.set_ylim(len(yy)-.5,-.5)
    for j,r in enumerate(phy):
        if r['run']=='52b':ax.axhspan(j-.46,j+.46,color='#d8efed',zorder=0)
        elif r['run']=='52d':ax.axhspan(j-.46,j+.46,color='#f7e5e7',zorder=0)
        elif j%2==0:ax.axhspan(j-.46,j+.46,color='#edf2f7',zorder=0)
for j,r in enumerate(phy):
    n=int(r['expected']);received=int(r['received']);loss=100*(n-received)/n
    c=TEAL if r['run']=='52b' else RED if r['run']=='52d' else BLUE
    axs[0].hlines(j,0,loss,color=GREY,lw=2);axs[0].scatter(loss,j,color=c,s=45,zorder=3)
    axs[0].text(loss+.2,j,f'{received}/{n}',va='center',fontsize=8,color=INK)
    ack=int(r['ack_timeout'])/n*100
    axs[1].hlines(j,0,ack,color=GREY,lw=2);axs[1].scatter(ack,j,color=c,s=45,zorder=3)
    axs[1].text(ack+8,j,f'{ack:.1f}',va='center',fontsize=8,color=INK)
axs[0].set_yticks(yy,labels);axs[0].set(xlim=(-.4,11.8),xlabel='UDP reply loss · %',title='A   Delivered / sent')
axs[1].set(xlim=(-10,455),xlabel='ACK timeout events / 100 UDP intervals',title='B   Normalized MAC activity')
heading(fig,'FIGURE 04   /   PHY AND POWER','6 Mb/s delivered reliably in this fixed-rate trial','14 selected configurations · 6,000 UDP intervals · green: 52b; red: 52d','ACK timeouts are interval event counts and may include other frames. Normalization is not a packet loss probability; 52e used another channel/monitor.')
save(fig,'phy-delivery')
# 05. Beacon association: independent axes in same unit, log scale, labels.
cases=list(csv.DictReader((P/'m79-beacon-cases.csv').open()))
fig,axs=plt.subplots(1,2,figsize=(12,5.6),sharey=True,gridspec_kw={'width_ratios':[1.2,1]})
fig.subplots_adjust(left=.15,right=.94,top=.73,bottom=.27,wspace=.22)
yy=np.arange(len(cases))
for ax in axs:grid(ax,'x');ax.set_ylim(len(yy)-.5,-.5)
for j,r in enumerate(cases):
    a=float(r['enable_to_start_ms']);b=float(r['beacon_success_to_start_us'])/1000
    axs[0].hlines(j,b,a,color=GREY,lw=2);axs[0].scatter(a,j,c=BLUE,s=55);axs[0].scatter(b,j,c=TEAL,s=55)
    axs[0].text(a*1.12,j,f'{a:.1f} ms',color=INK,va='center',fontsize=8)
    axs[0].text(b*1.13,j,f'{b*1000:.0f} µs',color=TEAL,va='center',fontsize=8)
    c=float(r['radio_beacon_interval_ms']);axs[1].hlines(j,102.4,c,color=GREY,lw=2);axs[1].scatter(c,j,c=GOLD,s=50)
    axs[1].text(c+2,j,f'{c:.1f}',va='center',fontsize=8,color=INK)
axs[0].set_yticks(yy,[f"Request {r['request']}" for r in cases])
axs[0].set(xscale='log',xlim=(.022,100),xlabel='Target interval · ms (log scale)',title='A   Target timing')
axs[0].set_xticks([.03,.1,1,10,100],['0.03','0.1','1','10','100'])
axs[1].axvline(102.4,color=TEAL,ls='--',lw=1.25)
axs[1].set(xlim=(97,170),xlabel='Radio beacon interval · ms',title='B   Observed beacon interval')
fig.legend(handles=[Line2D([],[],marker='o',color=TEAL,ls='',label='Beacon completion → TCP TX start'),Line2D([],[],marker='o',color=BLUE,ls='',label='Enable → TCP TX start'),Line2D([],[],color=TEAL,ls='--',label='Nominal beacon interval: 102.4 ms')],loc='lower center',bbox_to_anchor=(.52,.09),ncol=3,fontsize=8,frameon=False)
heading(fig,'FIGURE 05   /   M79 EVENT CORRELATION','A long wait ends shortly after beacon completion','Six recorded long TX histories · left: ESP cycle counter; right: monitor clock','Both target intervals end at TCP TX start but begin at different events. These are associations, not proof of beacon or CCA/NAV causality.')
save(fig,'beacon-timing')
# 06. Final series in request order, with bin summaries and all >100 ms events.
k=selected[-1]; r=sorted(groups[k],key=lambda q:int(q['index']) if 'index' in q else int(q['request_index']))
a=arr(r); indices=np.arange(1,len(a)+1); blocks=a.reshape(-1,100); centers=np.arange(50,10000,100)
med=np.median(blocks,axis=1);q95=np.percentile(blocks,95,axis=1);q99=np.percentile(blocks,99,axis=1)
fig,ax=plt.subplots(figsize=(12,5.9));fig.subplots_adjust(left=.095,right=.96,top=.73,bottom=.27)
ax.fill_between(centers,med,q95,color='#b5dbdc',alpha=.8,label='Median to p95 (100-request blocks)')
ax.plot(centers,med,color=TEAL,lw=1.8,label='Block median');ax.plot(centers,q99,color=BLUE,lw=1.5,label='Block p99')
idx=a>100;ax.scatter(indices[idx],a[idx],color=RED,s=35,zorder=5,label='Individual total > 100 ms')
i=np.argmax(a);ax.annotate(f'Request {i+1}: {a[i]:,.0f} ms',xy=(i+1,a[i]),xytext=(i+1+650,1300),arrowprops={'arrowstyle':'-','color':RED},color=RED,fontsize=9,fontweight='bold')
ax.axhline(100,color=GREY,ls='--',lw=1);grid(ax)
ax.set(xlim=(0,10000),yscale='log',ylim=(15,3800),xlabel='Request index (order, not elapsed time)',ylabel='Total duration · ms (log scale)')
ax.set_yticks([20,50,100,300,1000,3000],[20,50,100,300,'1k','3k'])
fig.legend(*ax.get_legend_handles_labels(),loc='lower center',bbox_to_anchor=(.51,.09),ncol=4,fontsize=8,frameon=False)
heading(fig,'FIGURE 06   /   FINAL M79 SERIES','The long tail is sparse, not a sustained slowdown','10,000 HTTP 200 responses · 23.268 ms median · 38.444 ms p99 · nine observations above 100 ms','All >100 ms individual observations shown; block quantiles describe the other requests without smoothing the rare tail away.')
save(fig,'m79-run-timeline')
