# 将 ELF 文件转换为 C 数组，以便嵌入到内核中

if [ $# -lt 2 ]; then
    echo "Usage: $0 <input_elf> <output_c>"
    echo "Example: $0 user/hello.elf kernel/hello_elf.c"
    exit 1
fi

INPUT_ELF="$1"
OUTPUT_C="$2"

if [ ! -f "$INPUT_ELF" ]; then
    echo "Error: Input file $INPUT_ELF not found"
    exit 1
fi

# 获取文件大小
SIZE=$(stat -c%s "$INPUT_ELF" 2>/dev/null || stat -f%z "$INPUT_ELF" 2>/dev/null)

# 生成 C 数组
cat > "$OUTPUT_C" << EOF
// Auto-generated file: ELF embedded in kernel
// Source: $INPUT_ELF
// Size: $SIZE bytes

#include <stdint.h>

const unsigned char hello_elf_data[] = {
EOF

# 使用 xxd 或 od 将二进制文件转换为 C 数组
if command -v xxd > /dev/null; then
    xxd -i "$INPUT_ELF" | sed 's/unsigned char.*\[/unsigned char hello_elf_data[]/' >> "$OUTPUT_C"
elif command -v od > /dev/null; then
    od -An -tx1 -v "$INPUT_ELF" | \
    awk '{for(i=1;i<=NF;i++) printf "0x%s,", $i; print ""}' | \
    sed 's/,$//' >> "$OUTPUT_C"
else
    echo "Error: Need xxd or od command"
    exit 1
fi

cat >> "$OUTPUT_C" << EOF
};

const unsigned int hello_elf_size = sizeof(hello_elf_data);
EOF

echo "Generated $OUTPUT_C with $SIZE bytes of ELF data"

