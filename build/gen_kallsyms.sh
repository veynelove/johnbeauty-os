# Copyright 2026 veyne.
# SPDX-License-Identifier: Apache-2.0

#!/bin/sh

set -u

NM=$1
ELF=$2
BITS=$3
ARCH=$4

TMP=$(mktemp)
trap 'rm -f "$TMP"' EXIT

"$NM" -n --defined-only "$ELF" |
    awk '$2 ~ /^[TtDdBbRrWw]$/ && NF >= 3 { print $1, $3 }' > "$TMP"

printf '.section .rodata.kallsyms, "a"\n'
printf '.balign 8\n'
printf '.globl jlos_kallsyms_addresses\n'
printf 'jlos_kallsyms_addresses:\n'
if [ "$BITS" = "64" ]; then
    awk '{ printf "  .quad 0x%s\n", $1 }' "$TMP"
else
    awk '{ printf "  .long 0x%s\n", $1 }' "$TMP"
fi

printf '.globl jlos_kallsyms_names\n'
printf 'jlos_kallsyms_names:\n'
if [ "$BITS" = "64" ]; then
    awk '{ printf "  .quad jlos_kallsyms_name_%d\n", NR - 1 }' "$TMP"
else
    awk '{ printf "  .long jlos_kallsyms_name_%d\n", NR - 1 }' "$TMP"
fi

index=0
while read -r addr name; do
    printf 'jlos_kallsyms_name_%d:\n' "$index"
    printf '  .asciz "%s"\n' "$name"
    index=$((index + 1))
done < "$TMP"

printf '.globl jlos_kallsyms_count\n'
printf 'jlos_kallsyms_count:\n'
printf '  .long %d\n' "$index"

if [ "$ARCH" = "arm64" ]; then
    printf '.section .note.GNU-stack, "", %%progbits\n'
else
    printf '.section .note.GNU-stack, "", @progbits\n'
fi