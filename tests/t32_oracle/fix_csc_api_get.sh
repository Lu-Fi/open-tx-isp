#!/bin/sh
# Build-time fix of the reference copy (ref/ itself stays untouched), openimp #1805: Matt Davis'
# recovered tisp_csc_api_get (PR #15 @ 2e2e06bc, 0x8edd4 of that build) builds the result from the
# bin section copy (csc_para+0) when its byte 0x62 is 1, or 0 with byte 0x63 below 2, and copies the
# API image (csc_para+8) otherwise.  The stock of the camera, tx-isp-t32.ko 71bfc866, has no such branch:
# tisp_csc_api_get 0x8ad54 (0x54 bytes) is lw a1,8(v1); memcpy(dst, a1, 92), i.e. always the API
# image that tisp_csc_init fills from its .data default (mode 0, BT.601 full) - what the driver
# follows since #1321 (light-box proven on PRJ007).  Take the memcpy path unconditionally.
sed -e '0,/^    if (branch) goto L_8ee30;$/s//    goto L_8ef0c;/'
