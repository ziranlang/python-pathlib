#include "../python/py_common.h"
#include <zx.h>

static Value mode_bits(Value selector, Value args) {
  Value arg = zx_get(args, 0);
  double value = zx_number(arg);
  if (zx_length(args) != 1 || !zxv_is_number(arg) || value != floor(value) ||
      fabs(value) > 4294967295.0) {
    py_throw("TypeError", "expected a file mode integer");
  }
  int mode = (int)((long long)value & 0xffff);
  int kind = mode & 0xf000;
  int op = (int)zx_number(selector);
  if (op == -1) {
    return zx(kind);
  }
  if (op == -2) {
    return zx(mode & 0xfff);
  }
  if (op >= 0) {
    return zx_bool(op != 0 && kind == op);
  }
  char text[11] = "?---------";
  text[0] = "?pc?d?b?-?l?s???"[kind >> 12];
  for (int i = 0; i < 9; i++) {
    if (mode & (256 >> i)) {
      text[i + 1] = "rwx"[i % 3];
    }
  }
  for (int i = 0; i < 3; i++) {
    int slot = 3 * (i + 1);
    if (mode & (2048 >> i)) {
      text[slot] = text[slot] == 'x' ? "sst"[i] : "SST"[i];
    }
  }
  return zxv_string(text);
}

static void zx_module_init(void) {
  zxv_export("filemode", zxv_bind(mode_bits, zx(-3)));

  /* CPython 3.13 exposes these tuple positions and flag values on every host. */

  zxv_export("ST_MODE", zx(0));
  zxv_export("ST_INO", zx(1));
  zxv_export("ST_DEV", zx(2));
  zxv_export("ST_NLINK", zx(3));
  zxv_export("ST_UID", zx(4));
  zxv_export("ST_GID", zx(5));
  zxv_export("ST_SIZE", zx(6));
  zxv_export("ST_ATIME", zx(7));
  zxv_export("ST_MTIME", zx(8));
  zxv_export("ST_CTIME", zx(9));

  zxv_export("SF_ARCHIVED", zx(0x00010000));
  zxv_export("SF_IMMUTABLE", zx(0x00020000));
  zxv_export("SF_APPEND", zx(0x00040000));
  zxv_export("SF_RESTRICTED", zx(0x00080000));
  zxv_export("SF_NOUNLINK", zx(0x00100000));
  zxv_export("SF_SNAPSHOT", zx(0x00200000));
  zxv_export("SF_FIRMLINK", zx(0x00800000));
  zxv_export("SF_DATALESS", zx(0x40000000));
  zxv_export("SF_SETTABLE", zx(0xffff0000));

  zxv_export("UF_NODUMP", zx(0x00000001));
  zxv_export("UF_IMMUTABLE", zx(0x00000002));
  zxv_export("UF_APPEND", zx(0x00000004));
  zxv_export("UF_OPAQUE", zx(0x00000008));
  zxv_export("UF_NOUNLINK", zx(0x00000010));
  zxv_export("UF_COMPRESSED", zx(0x00000020));
  zxv_export("UF_TRACKED", zx(0x00000040));
  zxv_export("UF_DATAVAULT", zx(0x00000080));
  zxv_export("UF_HIDDEN", zx(0x00008000));
  zxv_export("UF_SETTABLE", zx(0x0000ffff));

  zxv_export("FILE_ATTRIBUTE_READONLY", zx(0x00000001));
  zxv_export("FILE_ATTRIBUTE_HIDDEN", zx(0x00000002));
  zxv_export("FILE_ATTRIBUTE_SYSTEM", zx(0x00000004));
  zxv_export("FILE_ATTRIBUTE_DIRECTORY", zx(0x00000010));
  zxv_export("FILE_ATTRIBUTE_ARCHIVE", zx(0x00000020));
  zxv_export("FILE_ATTRIBUTE_DEVICE", zx(0x00000040));
  zxv_export("FILE_ATTRIBUTE_NORMAL", zx(0x00000080));
  zxv_export("FILE_ATTRIBUTE_TEMPORARY", zx(0x00000100));
  zxv_export("FILE_ATTRIBUTE_SPARSE_FILE", zx(0x00000200));
  zxv_export("FILE_ATTRIBUTE_REPARSE_POINT", zx(0x00000400));
  zxv_export("FILE_ATTRIBUTE_COMPRESSED", zx(0x00000800));
  zxv_export("FILE_ATTRIBUTE_OFFLINE", zx(0x00001000));
  zxv_export("FILE_ATTRIBUTE_NOT_CONTENT_INDEXED", zx(0x00002000));
  zxv_export("FILE_ATTRIBUTE_ENCRYPTED", zx(0x00004000));
  zxv_export("FILE_ATTRIBUTE_INTEGRITY_STREAM", zx(0x00008000));
  zxv_export("FILE_ATTRIBUTE_VIRTUAL", zx(0x00010000));
  zxv_export("FILE_ATTRIBUTE_NO_SCRUB_DATA", zx(0x00020000));

  zxv_export("S_ENFMT", zx(1024));
  zxv_export("S_IEXEC", zx(64));
  zxv_export("S_IFBLK", zx(24576));
  zxv_export("S_IFCHR", zx(8192));
  zxv_export("S_IFDIR", zx(16384));
  zxv_export("S_IFDOOR", zx(0));
  zxv_export("S_IFIFO", zx(4096));
  zxv_export("S_IFLNK", zx(40960));
  zxv_export("S_IFMT", zxv_bind(mode_bits, zx(-1)));
  zxv_export("S_IFPORT", zx(0));
  zxv_export("S_IFREG", zx(32768));
  zxv_export("S_IFSOCK", zx(49152));
  zxv_export("S_IFWHT", zx(0));
  zxv_export("S_IMODE", zxv_bind(mode_bits, zx(-2)));
  zxv_export("S_IREAD", zx(256));
  zxv_export("S_IRGRP", zx(32));
  zxv_export("S_IROTH", zx(4));
  zxv_export("S_IRUSR", zx(256));
  zxv_export("S_IRWXG", zx(56));
  zxv_export("S_IRWXO", zx(7));
  zxv_export("S_IRWXU", zx(448));
  zxv_export("S_ISBLK", zxv_bind(mode_bits, zx(24576)));
  zxv_export("S_ISCHR", zxv_bind(mode_bits, zx(8192)));
  zxv_export("S_ISDIR", zxv_bind(mode_bits, zx(16384)));
  zxv_export("S_ISDOOR", zxv_bind(mode_bits, zx(0)));
  zxv_export("S_ISFIFO", zxv_bind(mode_bits, zx(4096)));
  zxv_export("S_ISGID", zx(1024));
  zxv_export("S_ISLNK", zxv_bind(mode_bits, zx(40960)));
  zxv_export("S_ISPORT", zxv_bind(mode_bits, zx(0)));
  zxv_export("S_ISREG", zxv_bind(mode_bits, zx(32768)));
  zxv_export("S_ISSOCK", zxv_bind(mode_bits, zx(49152)));
  zxv_export("S_ISUID", zx(2048));
  zxv_export("S_ISVTX", zx(512));
  zxv_export("S_ISWHT", zxv_bind(mode_bits, zx(0)));
  zxv_export("S_IWGRP", zx(16));
  zxv_export("S_IWOTH", zx(2));
  zxv_export("S_IWRITE", zx(128));
  zxv_export("S_IWUSR", zx(128));
  zxv_export("S_IXGRP", zx(8));
  zxv_export("S_IXOTH", zx(1));
  zxv_export("S_IXUSR", zx(64));
}
