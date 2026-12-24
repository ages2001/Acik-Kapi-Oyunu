import numpy as np, sys
from PIL import Image
VGA=np.array([0,0x800000,0x008000,0x808000,0x000080,0x800080,0x008080,0x808080,0xC0C0C0,0xFF0000,0x00FF00,0xFFFF00,0x0000FF,0xFF00FF,0x00FFFF,0xFFFFFF])
P=np.stack([(VGA>>16)&255,(VGA>>8)&255,VGA&255],1).astype(float)
# what the NT 3.1 VGA driver really shows (measured from a screenshot of the guest)
SHOW=np.array([(0,0,0),(168,0,0),(0,168,0),(168,168,0),(0,0,168),(168,0,168),(0,168,168),(128,128,128),(192,192,192),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)],float)
BAY=np.array([0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5])
W=np.array([3,4,2.])
def table(lam,gam,bits=4,n=16):
    L=1<<bits; f=lambda v: 255*(v/255.0)**gam
    p=f(P); lum=P@np.array([77,150,29.])
    lv=np.arange(L)*255.0/(L-1); c=np.stack(np.meshgrid(lv,lv,lv,indexing='ij'),-1).reshape(-1,3); t=f(c)
    # penalty in the plain (perceptual) space
    pen=(((c[:,None,:]-P[None])**2)*W).sum(2)*lam
    e=np.zeros_like(t); cd=np.zeros((len(c),n),int)
    for i in range(n):
        d=(((t+e)[:,None,:]-p[None])**2*W).sum(2)+pen
        b=d.argmin(1); cd[:,i]=b; e+=t-p[b]
    o=np.argsort(lum[cd],axis=1,kind='stable'); cd=np.take_along_axis(cd,o,1)
    return cd[:,BAY]
def dither(im,T,bits=4):
    a=np.asarray(im.convert('RGB')).astype(int); h,w,_=a.shape; s=8-bits
    q=((a[...,0]>>s)<<(2*bits))|((a[...,1]>>s)<<bits)|(a[...,2]>>s)
    y,x=np.mgrid[0:h,0:w]; return T[q,(y&3)*4+(x&3)]
def show(ix,pal=P): return Image.fromarray(pal[ix].astype(np.uint8))
def blur(a,s):
    k=np.exp(-0.5*(np.arange(-6,7)/s)**2); k/=k.sum()
    for ax in (0,1): a=np.apply_along_axis(lambda m: np.convolve(m,k,'same'),ax,a)
    return a
def lin(v): return (v/255.0)**2.2
def score(im,ix,s=1.5):
    a=lin(np.asarray(im.convert('RGB')).astype(float)); b=lin(P[ix])
    A=blur(a,s)**(1/2.2)*255; B=blur(b,s)**(1/2.2)*255
    return np.sqrt((((A-B)**2)*W/9).sum(2).mean())
if __name__=='__main__':
    im=Image.open('/tmp/games/m/w1.png').convert('RGB').crop((4,40,636,467))
    for gam in (1.0,1.6,2.2):
        for lam in (0,0.1,0.3,1.0):
            T=table(lam,gam); ix=dither(im,T); print(gam,lam,'error seen at 1.5 px %.1f, 3 px %.1f'%(score(im,ix),score(im,ix,3)))
            show(ix).save('/tmp/games/dit/g%.1f_l%.1f.png'%(gam,lam))
