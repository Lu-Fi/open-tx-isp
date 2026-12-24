# ispcore_frame_channel_reqbufs (t41, openimp #1943): channel flags +0x14 (bit 5 clear = store the count), core pointer +0x20
# (NULL or a core state: lock +0xa8, count byte +0xd3); the lock call is recorded with the lock address (the unlock is inline on ours) (stock 0x7f598).
ispcore_frame_channel_reqbufs ispcore_frame_channel_reqbufs v0 nest:64:0x14=0,0x20,0xffffffdf,0xffffffff:0x20=[buf:512] buf:16
ispcore_frame_channel_reqbufs ispcore_frame_channel_reqbufs v0 st:64:0x14=0,0x20:0x20=0 buf:16
NOP private_spin_unlock_irqrestore
CALLS __private_spin_lock_irqsave:1
KEEPV1
