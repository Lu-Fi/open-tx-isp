#!/bin/sh
# check_t21_crop_scaler_attr.sh [driver/t21]   (Lu-Fi/openimp#1117)
# T21 core event 0x3000009 (live crop/scaler) must build the stock attr layout
# {1, out_w, out_h, 1, crop_left, crop_top, crop_w, crop_h} (tx-isp-t21.ko ispcore_pad_event_handle
# 0x32440-0x324f0); the machine lift had {1, 1, crop_h, crop_top, crop_w, crop_left}.
d=${1:-$(dirname "$0")/../driver/t21}
f=$d/tx_isp_t21_recovered.c
[ -f "$f" ] || { echo "usage: $0 [driver/t21]" >&2; exit 2; }
blk=$(awk 'index($0,"int32_t ispcore_pad_event_handle(int32_t *arg1"){fn=1} fn&&index($0,"case 0x3000009:"){on=1} on{print} on&&/return 0;/{exit}' "$f")
fail=0
for want in 'attr\[0\] = 1;' 'attr\[1\] = out_width;' 'attr\[2\] = out_height;' 'attr\[3\] = 1;' \
    'attr\[4\] = format->crop_left;' 'attr\[5\] = format->crop_top;' 'attr\[6\] = format->crop_width;' \
    'attr\[7\] = format->crop_height;' 'attr\[6\] = out_width;' 'attr\[7\] = out_height;' \
    'tisp_channel_attr_set_crop_scaler(channel->channel_id, attr);'; do
    echo "$blk" | grep -q "$want" || { echo "check_t21_crop_scaler_attr: missing '$want' in case 0x3000009"; fail=1; }
done
[ $fail -eq 0 ] && echo "check_t21_crop_scaler_attr: OK"
exit $fail
