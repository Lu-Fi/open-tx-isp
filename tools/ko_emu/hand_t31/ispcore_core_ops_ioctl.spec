# ispcore_core_ops_ioctl (t31, openimp #1943): subdev state spec. sd->ops +196, ops->core +0 (init +4), ops->sensor +12
# (sync_sensor_attr +4), 16 sub-module slots +56..+116; cmd 0x1000000 (init) / 0x1000001 (sync) / 0 (other).  The callbacks
# are the fn stubs cinit / ssync (0, -ENOIOCTLCMD, error).  Random buffers never held a callable ops chain.
ispcore_core_ops_ioctl ispcore_core_ops_ioctl v0 nest:512:196=[nest:16:0=[nest:8:4=0x70000f00]:12=[nest:8:4=0x70000f10]]:56=[nest:256:196=[nest:16:0=[nest:8:4=0x70000f00]:12=[nest:8:4=0x70000f10]]]:60=0:64=0:68=0:72=0:76=0:80=0:84=0:88=0:92=0:96=0:100=0:104=0:108=0:112=0:116=[nest:256:196=[nest:16:0=[nest:8:4=0x70000f00]:12=[nest:8:4=0x70000f10]]] r:0x1000000:0x1000001 st:16:0=0,1
ispcore_core_ops_ioctl ispcore_core_ops_ioctl v0 nest:512:196=[nest:16:0=[nest:8:4=0x70000f00]:12=[nest:8:4=0x70000f10]]:56=0:60=0:64=0:68=0:72=0:76=0:80=0:84=0:88=0:92=0:96=0:100=0:104=0:108=0:112=0:116=0 r:0x1000000:0x1000001 st:16:0=0,1
ispcore_core_ops_ioctl ispcore_core_ops_ioctl v0 nest:512:196=[nest:16:0=[nest:8:4=0x70000f00]:12=[nest:8:4=0x70000f10]]:56=0:60=[nest:256:196=[nest:16:0=[nest:8:4=0]:12=[nest:8:4=0]]]:64=[nest:256:196=[nest:16:0=0:12=0]]:68=0:72=0:76=0:80=0:84=0:88=0:92=0:96=0:100=0:104=0:108=0:112=[nest:256:196=[nest:16:0=[nest:8:4=0x70000f00]:12=[nest:8:4=0x70000f10]]]:116=0 r:0x1000000:0x1000001 st:16:0=0,1
ispcore_core_ops_ioctl ispcore_core_ops_ioctl v0 nest:512:196=[nest:16:0=[nest:8:4=0]:12=[nest:8:4=0]]:56=[nest:256:196=[nest:16:0=[nest:8:4=0x70000f00]:12=[nest:8:4=0x70000f10]]]:60=0:64=0:68=0:72=0:76=0:80=0:84=0:88=0:92=0:96=0:100=0:104=0:108=0:112=0:116=0 r:0x1000000:0x1000001 st:16:0=0,1
ispcore_core_ops_ioctl ispcore_core_ops_ioctl v0 nest:512:196=[nest:16:0=0:12=0]:56=[nest:256:196=[nest:16:0=[nest:8:4=0x70000f00]:12=[nest:8:4=0x70000f10]]]:60=[nest:256:196=[nest:16:0=[nest:8:4=0x70000f00]:12=[nest:8:4=0x70000f10]]]:64=0:68=0:72=0:76=0:80=0:84=0:88=0:92=0:96=0:100=0:104=0:108=0:112=0:116=0 r:0x1000000:0x1000001 st:16:0=0,1
# RUN-OURS ispcore_subdev_event
FN cinit ssync
NOP isp_printf
CALLS isp_printf:0 cinit:2=0,-515,-22,0,5 ssync:2=0,-515,-22,0,7
KEEPV1
