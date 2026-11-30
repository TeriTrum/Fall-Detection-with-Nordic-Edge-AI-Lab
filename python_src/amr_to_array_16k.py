import sys

VALUES_PER_LINE = 16
AMRWB_MAGIC = b"#!AMR-WB\n"   # 9 byte, khac AMR-NB (6 byte)

def convert(input_amrwb, output_header, array_name):
    with open(input_amrwb, 'rb') as f:
        data = f.read()

    if data[:len(AMRWB_MAGIC)] == AMRWB_MAGIC:
        data = data[len(AMRWB_MAGIC):]
        print(f"Da bo qua {len(AMRWB_MAGIC)} byte magic header '#!AMR-WB'")
    else:
        print("CANH BAO: khong tim thay magic header '#!AMR-WB\\n' o dau file - "
              "kiem tra lai file .amr co dung dinh dang khong")

    print(f"Dung luong du lieu AMR-WB: {len(data)} byte")

    header_guard = output_header.upper().replace('.', '_').replace('-', '_')

    with open(output_header, 'w') as f:
        f.write(f"#ifndef {header_guard}\n#define {header_guard}\n\n")
        f.write("#include <stdint.h>\n\n")
        f.write(f"#define AMRWB_DATA_SIZE {len(data)}\n\n")
        f.write(f"static const uint8_t {array_name}[AMRWB_DATA_SIZE] = {{\n")

        for i in range(0, len(data), VALUES_PER_LINE):
            chunk = data[i:i + VALUES_PER_LINE]
            line = ", ".join(f"0x{b:02X}" for b in chunk)
            f.write(f"    {line},\n")

        f.write("};\n\n")
        f.write(f"#endif /* {header_guard} */\n")

    print(f"Da xuat: {output_header}")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        print(f"Cach dung: python {sys.argv[0]} input.amr output.h [ten_mang]")
        sys.exit(1)

    input_amrwb = sys.argv[1]
    output_header = sys.argv[2]
    array_name = sys.argv[3] if len(sys.argv) > 3 else "audio_amrwb_bitstream"

    convert(input_amrwb, output_header, array_name)