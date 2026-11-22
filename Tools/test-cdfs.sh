#!/bin/sh
set -u
if [ "$#" -ne 2 ]; then
    echo "Usage: test-cdfs.sh qemu iso" >&2
    exit 1
fi
qemu=$1
iso=$2
log_dir=$(dirname "$iso")
run_case() {
    label=$1
    shift
    echo "Testing native CD reads: $label..."
    "$qemu" -m 256 -display none -monitor none -serial none \
        -debugcon "file:$log_dir/atapi-$label.log" -no-reboot \
        -device isa-debug-exit,iobase=0xf4,iosize=4 "$@" -boot d
    status=$?
    if [ "$status" -ne 33 ]; then
        echo "ERROR: Native guest tests failed. QEMU exit code: $status" >&2
        return 1
    fi
}
for index in 0 1 2 3; do
    run_case "index-$index" -drive "file=$iso,format=raw,if=ide,index=$index,media=cdrom,readonly=on" || exit $?
done
echo "Testing an ATA disk and an empty CD alongside the boot CD..."
"$qemu" -m 256 -display none -monitor none -serial none \
    -debugcon "file:$log_dir/atapi-mixed.log" -no-reboot \
    -device isa-debug-exit,iobase=0xf4,iosize=4 \
    -drive "file=$iso,format=raw,if=ide,index=0,media=disk,snapshot=on" \
    -drive if=ide,index=1,media=cdrom \
    -drive "file=$iso,format=raw,if=ide,index=3,media=cdrom,readonly=on" -boot d
status=$?
[ "$status" -eq 33 ] || { echo "ERROR: Native guest tests failed. QEMU exit code: $status" >&2; exit 1; }
echo "Native guest tests passed."
