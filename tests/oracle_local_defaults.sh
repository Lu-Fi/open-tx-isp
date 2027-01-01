# oracle_local_defaults.sh (sourced, openimp #1564): default oracle inputs on the Lu-Fi build host, so the oracles that
# use them run in a plain `make -C tests check` there (vendor modules are never part of the repository).  Every
# variable is set only when it is unset AND the file exists; elsewhere nothing changes and the oracles SKIP as before.
# ORACLE_LOCAL_DIR = the host's scratch dir with audit/delift/vendor-ko and delift-ref (reference thingino builds).
_old=${ORACLE_LOCAL_DIR:-/mnt/NVMe/git/scratch-clones/session-110bf918}
_odef() { eval "[ -n \"\${$1:-}\" ]" && return 0; [ -r "$2" ] && eval "$1=\$2; export $1"; return 0; }
_odef T23_OEM_KO "$_old/audit/delift/vendor-ko/tx-isp-t23.ko"
_odef T23_KBUILD_CMD "$_old/delift-ref/tplink_tapo_c500-g1128-192.168.10.23/build/open-tx-isp-custom/driver/t23/.tx_isp_t23_core.o.cmd"
_odef T40_OEM_KO "$_old/audit/delift/vendor-ko/tx-isp-t40.ko"
_odef T40_KBUILD_CMD "$_old/delift-ref/eufy_t8416_t40xp_sc830_aic8800d40-b1255-192.168.10.184/build/open-tx-isp-ea29fe5af271b3c969ad7fa289b26ddb7180eae3/driver/t40/.tx_isp_t40_recovered.o.cmd"
_odef T23_FLOW_KIT "$_old/flow-kit/t23"
_odef T32_FLOW_KIT "$_old/flow-kit/t32"
_odef T33_FLOW_KIT "$_old/flow-kit/t33"
_odef T40_FLOW_KIT "$_old/flow-kit/t40"
_odef T41_FLOW_KIT "$_old/flow-kit/t41"
unset _old
