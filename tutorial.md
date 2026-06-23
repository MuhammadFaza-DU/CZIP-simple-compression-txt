# `czip` Usage Tutorial

This guide explains how to use `czip` to compress, decompress, verify, and inspect compressed files.

`czip` is a CLI program, so you run it from a terminal such as PowerShell.

## 1. Setup

Make sure you are inside the project folder:

```powershell
cd "D:\Project C\Kompresi File Sederhana"
```

If the binary file does not exist yet, compile the project first:

```powershell
mingw32-make
```

After the build succeeds, you should see this file:

```powershell
.\czip.exe
```

## 2. Important Note for PowerShell Users

In PowerShell, an executable file in the current folder must be run with the `.\` prefix.

Correct:

```powershell
.\czip.exe help
```

Incorrect:

```powershell
czip.exe help
```

If you type `czip.exe help`, PowerShell may say the command was not found, even when the file is actually there.

## 3. Basic Command Format

The basic command format is:

```powershell
.\czip.exe <command> [options] <file...>
```

Example:

```powershell
.\czip.exe compress -a auto file.txt
```

## 4. Available Commands

Available commands:

- `compress` or `c`: compress one or more files
- `decompress` or `d`: decompress a compressed file
- `verify` or `v`: verify the integrity of a compressed file
- `info` or `i`: show metadata from a compressed file
- `help` or `h`: show help information

## 5. Compress Files

### 5.1 Automatic compression

The program will choose the best algorithm based on an initial file analysis.

```powershell
.\czip.exe compress -a auto file.txt
```

Another example:

```powershell
.\czip.exe c -a auto report.txt
```

The output will usually become:

- `file.rle` if RLE is selected
- `file.huf` if Huffman is selected

### 5.2 Compress with RLE

```powershell
.\czip.exe compress -a rle data.txt
```

The result will be a file with the `.rle` extension.

### 5.3 Compress with Huffman

```powershell
.\czip.exe compress -a huffman data.txt
```

The result will be a file with the `.huf` extension.

### 5.4 Choose a custom output name

```powershell
.\czip.exe compress -a huffman -o result.huf data.txt
```

If the output file already exists, the program will refuse to overwrite it unless you add `--force`.

### 5.5 Overwrite an existing output file

```powershell
.\czip.exe compress -a auto -o result.huf data.txt --force
```

## 6. Decompress Files

### 6.1 Decompress a `.huf` file

```powershell
.\czip.exe decompress file.huf
```

Or use the short version:

```powershell
.\czip.exe d file.huf
```

By default, the program will try to restore the file name by removing the `.huf` or `.rle` extension.

Examples:

- `report.huf` becomes `report`
- `archive.rle` becomes `archive`

### 6.2 Decompress a `.rle` file

```powershell
.\czip.exe decompress file.rle
```

### 6.3 Choose a custom decompressed output name

```powershell
.\czip.exe decompress -o original_result.txt file.huf
```

### 6.4 Overwrite an existing decompressed file

```powershell
.\czip.exe decompress -o result.txt file.huf --force
```

## 7. Verify Compressed Files

The `verify` command checks whether a compressed file is still valid and whether its checksum matches.

```powershell
.\czip.exe verify file.huf
```

Another example:

```powershell
.\czip.exe verify file.rle
```

This is useful when you want to check file integrity without writing a decompressed output file.

## 8. View File Information

Use `info` to view metadata from a compressed file.

```powershell
.\czip.exe info file.huf
```

Example output:

```text
File      : file.huf
Version   : 1
Algo      : Huffman
Orig size : 12345
CRC32     : a1b2c3d4
Data size : 6789
Padding   : 0
Codebook  : 42
```

This command is helpful when you want to know which algorithm was used and how large the original data was.

## 9. Process Multiple Files at Once

The program supports multiple files in one command.

Example:

```powershell
.\czip.exe compress -a auto file1.txt file2.txt file3.txt
```

Example with a file pattern:

```powershell
.\czip.exe compress -a auto *.txt
```

Example for verifying many files:

```powershell
.\czip.exe verify *.huf
```

The program will process the files one by one and show a summary at the end.

## 10. Available Options

### `-a`, `--algo`

Choose the compression algorithm:

```powershell
.\czip.exe compress -a auto file.txt
.\czip.exe compress -a rle file.txt
.\czip.exe compress -a huffman file.txt
```

Valid values:

- `auto`
- `rle`
- `huffman`

### `-o`, `--output`

Choose the output file name:

```powershell
.\czip.exe compress -a huffman -o result.huf data.txt
.\czip.exe decompress -o result.txt data.huf
```

### `-f`, `--force`

Force overwrite when the output file already exists:

```powershell
.\czip.exe compress -a auto -o result.huf data.txt --force
```

### `-k`, `--keep`

This flag is available in the CLI for option compatibility. In the current implementation, input files are not removed after compression or decompression anyway.

Example:

```powershell
.\czip.exe compress -a auto data.txt --keep
```

### `-q`, `--quiet`

Reduce terminal output:

```powershell
.\czip.exe verify file.huf --quiet
```

### `-v`, `--verbose`

Verbose mode is available as a CLI option. For now, extra detailed output is still minimal, but the flag can already be used.

```powershell
.\czip.exe compress -a auto file.txt --verbose
```

### `--stats`

Show process statistics after the operation finishes. Statistics are currently enabled by default.

```powershell
.\czip.exe compress -a auto file.txt --stats
```

### `--no-check`

Skip CRC32 verification during `decompress` or `verify`.

Only use this when you really need it.

```powershell
.\czip.exe decompress file.huf --no-check
.\czip.exe verify file.huf --no-check
```

## 11. Everyday Usage Examples

### Compress a normal text file

```powershell
.\czip.exe compress -a auto notes.txt
```

### Compress a log file with Huffman

```powershell
.\czip.exe compress -a huffman server.log
```

### Compress several text files at once

```powershell
.\czip.exe compress -a auto *.txt
```

### Decompress a compressed file

```powershell
.\czip.exe decompress notes.huf
```

### Check whether a compressed file is still valid

```powershell
.\czip.exe verify notes.huf
```

### View compressed file metadata

```powershell
.\czip.exe info notes.huf
```

## 12. If an Error Happens

### Error: command not found

If you see an error saying the executable was not found, make sure you run:

```powershell
.\czip.exe help
```

instead of:

```powershell
czip.exe help
```

### Error: output file already exists

This means the target file already exists. Use `--force` if you really want to overwrite it:

```powershell
.\czip.exe compress -a auto -o result.huf data.txt --force
```

### Error: invalid or unsupported format

This means the file given to `decompress`, `verify`, or `info` is not a valid `czip` compressed file, or the file is damaged.

### Error: CRC32 mismatch

This means the compressed file content does not match the stored checksum. The file may be damaged, incomplete, or modified.

## 13. Important Command Summary

```powershell
.\czip.exe help
.\czip.exe compress -a auto file.txt
.\czip.exe compress -a rle file.txt
.\czip.exe compress -a huffman file.txt
.\czip.exe decompress file.huf
.\czip.exe decompress file.rle
.\czip.exe verify file.huf
.\czip.exe info file.huf
.\czip.exe compress -a auto *.txt
```

## 14. Usage Tips

- Use `-a auto` if you are not sure which algorithm is best
- Use `info` to check the metadata inside a compressed file
- Use `verify` before distribution or important backups
- Use `--force` carefully because it will overwrite existing output files
- Always run the executable with the `.\` prefix when using PowerShell
