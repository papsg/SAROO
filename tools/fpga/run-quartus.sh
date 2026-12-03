#!/bin/bash
# Keep Altera's binaries and environment setup intact. ARM Docker hosts use
# explicit user-mode emulation; no host-wide binfmt registration is changed.
saroo_tool=$1
shift
case "$saroo_tool" in
    quartus_sh|quartus_map|quartus_fit|quartus_asm|quartus_sta|quartus_cpf) ;;
    *) echo 'Unsupported Quartus build tool' >&2; exit 2 ;;
esac
export QUARTUS_ROOTDIR=/opt/quartus/quartus
export CMD_NAME=$saroo_tool
. "$QUARTUS_ROOTDIR/adm/qenv.sh"
if test "$QENV_STATUS" != 0; then exit "$QENV_STATUS"; fi
if test "${SAROO_QEMU:-0}" = 1; then
    exec /saroo/qemu-x86_64-static "$QUARTUS_BINDIR/$saroo_tool" "$@"
fi
exec "$QUARTUS_BINDIR/$saroo_tool" "$@"
