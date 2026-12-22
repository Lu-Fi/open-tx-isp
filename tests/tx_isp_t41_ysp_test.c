#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../driver/t41/tx_isp_t41_ysp.h"
int main(void)
{
	unsigned char p[T41_YSP_PARAM_BYTES+2],s[T41_YSP_STATE_BYTES+2],before[sizeof(s)];
	struct t41_dpc_word words[79],saved[79];
	unsigned int i,gain;
	memset(p,0,sizeof(p)); memset(s,0xa5,sizeof(s)); memset(words,0xa7,sizeof(words));
	memcpy(before,s,sizeof(s)); memcpy(saved,words,sizeof(words));
	assert(t41_ysp_interpolate(p+1,T41_YSP_PARAM_BYTES-1,s+1,T41_YSP_STATE_BYTES,0)<0);
	assert(t41_ysp_interpolate(p+1,T41_YSP_PARAM_BYTES,s+1,T41_YSP_STATE_BYTES-1,0)<0);
	/* no upper gain limit (stock sra + last knot, openimp #1777): ~0U is accepted */ assert(t41_ysp_interpolate(p+1,T41_YSP_PARAM_BYTES,s+1,T41_YSP_STATE_BYTES,~0U)>=0); memcpy(s,before,sizeof(s));
	assert(!memcmp(s,before,sizeof(s)));
	assert(t41_ysp_pack_static(p+1,T41_YSP_PARAM_BYTES,words+1,12)<0);
	assert(t41_ysp_pack_dynamic(p+1,T41_YSP_PARAM_BYTES,s+1,T41_YSP_STATE_BYTES,words+1,76)<0);
	assert(!memcmp(words,saved,sizeof(words)));
	for(i=0;i<11;++i) p[1+0x70c+i]=i*20;
	for(gain=0;gain<=16U<<16;gain+=1024) {
		unsigned int clamped=gain>10U<<16 ? 10U<<16 : gain;
		assert(!t41_ysp_interpolate(p+1,T41_YSP_PARAM_BYTES,s+1,T41_YSP_STATE_BYTES,gain));
		assert(t41_tmo_le16(s+1+0x12)==((clamped*20U+32768)>>16));
		assert(s[0]==0xa5 && s[sizeof(s)-1]==0xa5 && s[2]==0xa5 && s[16]==0xa5);
		assert(t41_ysp_pack_static(p+1,T41_YSP_PARAM_BYTES,words+1,77)==13);
		assert(t41_ysp_pack_dynamic(p+1,T41_YSP_PARAM_BYTES,s+1,T41_YSP_STATE_BYTES,words+1,77)==77);
		assert(!memcmp(words,saved,sizeof(words[0])));
		assert(!memcmp(words+78,saved+78,sizeof(words[0])));
	}
	for(i=0;i<256;++i) {
		unsigned char ramp[]={250,i,7};
		unsigned int k;
		for(k=0;k<8;++k) {
			int expected=250+(int)k*((int)i-128);
			unsigned int word=t41_ysp_ramp_word(ramp,(k/4)*4);
			if(expected<7) expected=7;
			if(expected>250) expected=250;
			assert(((word>>((k%4)*8))&255)==(unsigned int)expected);
		}
	}
	{	/* #1380: SetSharpness -> stock tisp_ysp_sharpness_set 0x5c088 (model from the vendor code, char arithmetic) */
		static unsigned char orig[T41_YSP_PARAM_BYTES], live[T41_YSP_PARAM_BYTES], keep[T41_YSP_PARAM_BYTES];
		unsigned int v, j;
		for (j = 0; j < sizeof(orig); j++) { orig[j] = (unsigned char)(j * 37 + 11); live[j] = (unsigned char)(j ^ 0x5a); }
		for (j = 0; j < 352; j++) orig[0x70c + j] = (unsigned char)j;	/* every byte value 0..255 */
		for (v = 0; v <= 256; v++) {
			memcpy(keep, live, sizeof(live));
			if (v > 255) { assert(t41_ysp_strength(orig, sizeof(orig), live, sizeof(live), v) < 0); continue; }
			assert(t41_ysp_strength(orig, sizeof(orig), live, sizeof(live), v) == 0);
			for (j = 0; j < sizeof(live); j++) {
				unsigned char b = orig[j], want;
				if (j < 0x70c || j >= 0x70c + 352) { assert(live[j] == keep[j]); continue; }
				if ((int)v < 0x81) want = (unsigned char)((int)(v * (unsigned int)b) >> 7);
				else want = (unsigned char)(b + (unsigned char)((int)((0xff - (unsigned int)b) * (v - 0x80)) >> 7));
				assert(live[j] == want);
			}
		}
		assert(t41_ysp_strength(orig, sizeof(orig), live, sizeof(live), 128) == 0 && memcmp(live + 0x70c, orig + 0x70c, 352) == 0);
		assert(t41_ysp_strength(NULL, sizeof(orig), live, sizeof(live), 1) < 0);
		assert(t41_ysp_strength(orig, T41_YSP_PARAM_BYTES - 1, live, sizeof(live), 1) < 0);
	}
	puts("t41 YSP interpolation, ramps, packing, unaligned buffers and bounds: ok");
	return 0;
}
