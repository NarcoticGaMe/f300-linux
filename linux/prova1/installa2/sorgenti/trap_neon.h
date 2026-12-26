/* trap_neon.h: 8 punti di luminosita' (c=1) o 4 coppie di colore (c=2). Vale se in larghezza bastano 16 byte e le righe attraversate sono al massimo 2 (+1 sotto); altrimenti ritorna 0 e si usa il ciclo normale.
 * Sul Cortex-A35 la tabella da 1 registro costa 3 cicli, quella da 3 ne costa 10: per questo si usano solo quelle da 1. Posizioni in 8.8 relative al primo punto. */
#ifdef __ARM_NEON
#include <arm_neon.h>
#define TN_MIX(a,b,w,i) vrshrn_n_u16(vmlal_u8(vmull_u8(a,i),b,w),7)
static const uint16_t tn_k[8]={0,1,2,3,4,5,6,7};
static inline __attribute__((always_inline)) int tn_otto(const uint8_t*s,int sp,int c,int fu,int fv,int du,int dv,uint8_t*o){int m=c==1?7:3,eu=fu+du*m,ev=fv+dv*m,x0=(fu<eu?fu:eu)>>16,x1=(fu<eu?eu:fu)>>16,y0=(fv<ev?fv:ev)>>16,y1=(fv<ev?ev:fv)>>16;if((x1-x0+2)*c>16||y1-y0>1)return 0;
 const uint8_t*p=s+y0*sp+x0*c;uint8x16_t r0=vld1q_u8(p),r1=vld1q_u8(p+sp);int bu=(fu-(x0<<16)+128)>>8,bv=(fv-(y0<<16)+128)>>8,su=(du+128)>>8,sv=(dv+128)>>8;uint8x8_t iu,ju,wu,wv,A,B,C,D,g=vdup_n_u8(128);
 uint16x8_t V;const int lu=((x1-x0+1)<<8)-1,lv=((y1-y0+1)<<8)-1;   /* l'arrotondamento non deve mai far uscire dalle righe e dai punti caricati */
#define TN_ST(X,l) vreinterpretq_u16_s16(vmaxq_s16(vminq_s16(vreinterpretq_s16_u16(X),vdupq_n_s16(l)),vdupq_n_s16(0)))
 if(c==1){uint16x8_t k=vld1q_u16(tn_k),U=TN_ST(vmlaq_n_u16(vdupq_n_u16(bu),k,su),lu);iu=vshrn_n_u16(U,8);wu=vshr_n_u8(vmovn_u16(U),1);ju=vadd_u8(iu,vdup_n_u8(1));V=TN_ST(vmlaq_n_u16(vdupq_n_u16(bv),k,sv),lv);}
 else{uint16x8_t z=TN_ST(vcombine_u16(vmla_n_u16(vdup_n_u16(bu),vld1_u16(tn_k),su),vdup_n_u16(0)),lu);uint16x4_t k=vld1_u16(tn_k),U=vget_low_u16(z),W=vget_low_u16(TN_ST(vcombine_u16(vmla_n_u16(vdup_n_u16(bv),k,sv),vdup_n_u16(0)),lv)),e=vshr_n_u16(vshl_n_u16(U,8),9);iu=vreinterpret_u8_u16(vmla_n_u16(vdup_n_u16(0x100),vshr_n_u16(U,8),0x202));wu=vreinterpret_u8_u16(vsli_n_u16(e,e,8));ju=vadd_u8(iu,vdup_n_u8(2));V=vcombine_u16(vzip1_u16(W,W),vzip2_u16(W,W));}
 wv=vshr_n_u8(vmovn_u16(V),1);
 A=vqtbl1_u8(r0,iu);B=vqtbl1_u8(r0,ju);C=vqtbl1_u8(r1,iu);D=vqtbl1_u8(r1,ju);uint8x8_t gu=vsub_u8(g,wu),gv=vsub_u8(g,wv),su0=TN_MIX(A,B,wu,gu),su1=TN_MIX(C,D,wu,gu);
 if(y1>y0){uint8x16_t r2=vld1q_u8(p+2*sp);uint8x8_t su2=TN_MIX(vqtbl1_u8(r2,iu),vqtbl1_u8(r2,ju),wu,gu),q=vceqz_u8(vshrn_n_u16(V,8));su0=vbsl_u8(q,su0,su1);su1=vbsl_u8(q,su1,su2);}
 vst1_u8(o,TN_MIX(su0,su1,wv,gv));return 1;}
#else
static inline int tn_otto(const uint8_t*s,int sp,int c,int fu,int fv,int du,int dv,uint8_t*o){(void)s;(void)sp;(void)c;(void)fu;(void)fv;(void)du;(void)dv;(void)o;return 0;}
#endif
