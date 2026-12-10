"""Independent high-level fixed-point model of the QOAPlay tc.S kernels.
Validated for the fixture's 22050 Hz tone, 2x oversampling, coefficients
29858/2910 and initial states. Not an exhaustive SH4AL-DSP hardware model.
"""
def s32(x):return (x+2**31)%2**32-2**31
def s16(x):return (x+2**15)%2**16-2**15
def mul(x,y):return s32(2*(s32(x)>>16)*(s32(y)>>16))

def tc(state,k,sample):
    a=state[0]<<16
    target=sample<<14
    c0,c1=(i<<16 for i in k)
    out=0
    for _ in range(32):
        low=mul(a,c0)
        high=s32(a+mul(c1,s32(0x40000000-a)))
        choose=abs(s32(target-low))>=abs(s32(target-high))
        a=high if choose else low
        out=(out<<1)|choose
    return out,[s16(a>>16)]

def sigma(state,k,sample,second=False):
    a,err,*rest=state
    acc2=rest[0] if rest else 0
    target=sample<<14
    c0,c1=(i<<16 for i in k)
    out=0
    for _ in range(32):
        high=s32(a+mul(c1,s32(0x40000000-a)))
        scaled=mul(c1,s32(a-target))
        err=s32(err)+scaled
        low=mul(a,c0)
        if second:
            total=err+acc2
            acc2=s32(total)
            choose=total<0
        else:
            choose=err<0
        a=high if choose else low
        out=(out<<1)|choose
    return out,[s32(a),s32(err)]+([acc2] if second else [])
