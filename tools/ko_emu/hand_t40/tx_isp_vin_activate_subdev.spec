# tx_isp_vin_activate_subdev (t40, openimp #1943): VIN state spec. Module state per input +312/+316/+320 (1 = slake -> 2), use
# count +324; the mutex calls are recorded with their argument (stock 0x6a7c: vin + 296).  Random state words never were 1.
tx_isp_vin_activate_subdev tx_isp_vin_activate_subdev v0 st:512:312=1,2,3:316=1,2,3:320=1,2,3
tx_isp_vin_activate_subdev tx_isp_vin_activate_subdev v0 pbuf:512
CALLS private_mutex_lock|mutex_lock:1 private_mutex_unlock|mutex_unlock:1
KEEPV1
