# CZIP

A C command-line tool for lossless file compression. Use run-length encoding
(RLE), Huffman coding, or automatic selection. The `verify` command checks the
stored CRC32 against the decoded data without writing an extracted file.

[Build and try it](#quickstart) · [Full command tutorial](tutorial.md)

## Quickstart

From the repository root, build with a C11 compiler and Make.

**Windows PowerShell** with MinGW GCC and `mingw32-make`:

```powershell
mingw32-make
.\czip.exe compress -a huffman -k -o sample.huf sample.txt
.\czip.exe verify sample.huf
.\czip.exe decompress -k -o sample.restored.txt sample.huf
```

**Linux or macOS** with a C11 compiler and `make`:

```sh
make
./czip compress -a huffman -k -o sample.huf sample.txt
./czip verify sample.huf
./czip decompress -k -o sample.restored.txt sample.huf
```

Use a test file named `sample.txt`, or change the input filename. The `-k`
flag keeps the input file. The examples write to separate output paths so you
can compare the extracted file with the original.

For a reproducible PowerShell fixture, save forty copies of `banana bandana`
followed by a newline:

```powershell
Set-Content -LiteralPath sample.txt -Value (("banana bandana`n") * 40) -Encoding Ascii -NoNewline
```

Output excerpt from that Windows run:

```text
czip: compressed 'sample.txt'
  Original size : 600 bytes (600.0 B)
  Compressed    : 212 bytes (212.0 B)
  Algorithm     : Huffman
czip: verified 'sample.huf'
  CRC32         : 29bc3bff
  Algorithm     : Huffman
```

The extracted file matched the original SHA-256. The sizes above describe this
fixture, not a general compression ratio or benchmark.

## Other commands

| Command | What it does |
| --- | --- |
| `compress -a rle` | Choose run-length encoding for the input. |
| `compress -a auto` | Let CZIP select an algorithm from the input. |
| `info` | Read archive metadata. |
| `verify` | Decode and check the archive without writing an output file. |
| `help` | Show commands and options. |

See the [tutorial](tutorial.md) for batch input, output names, and other
options. Run `mingw32-make test` on Windows or `make test` on Linux or macOS
to run the included tests.
