#include "../python/py_common.h"
#include "../python/py_text.h"
#include <zx.h>

static Value commonprefix(Value unused, Value args) {
  (void)unused;
  if (zx_length(args) != 1) {
    py_throw("TypeError", "expected one sequence");
  }
  Value items = py_to_array(zx_get(args, 0));
  if (!zx_length(items)) {
    return zx("");
  }
  Value first = zx_get(items, 0);
  int n = zx_length(first);
  for (int i = 1; i < zx_length(items); i++) {
    Value current = zx_get(items, i);
    if (zxv_is_string(first) != zxv_is_string(current)) {
      py_throw("TypeError", "cannot mix path types");
    }
    int end = zx_length(current);
    if (n > end) {
      n = end;
    }
    for (int j = 0; j < n; j++) {
      if (!zxv_equal(zx_get(first, j), zx_get(current, j))) {
        n = j;
        break;
      }
    }
  }
  return py_head(first, n);
}

static void zx_module_init(void) {
  zxv_export("commonprefix", zxv_bind(commonprefix, zx_null()));
  /* Share the same filesystem, descriptor checks and missing-path sentinel as os.path.
   */
  zxv_export("ALLOW_MISSING", zx_import("./os_path.c", "ALLOW_MISSING"));
  zxv_export("exists", zx_import("./os_path.c", "exists"));
  zxv_export("lexists", zx_import("./os_path.c", "lexists"));
  zxv_export("isdir", zx_import("./os_path.c", "isdir"));
  zxv_export("isfile", zx_import("./os_path.c", "isfile"));
  zxv_export("islink", zx_import("./os_path.c", "islink"));
  zxv_export("isjunction", zx_import("./os_path.c", "isjunction"));
  zxv_export("isdevdrive", zx_import("./os_path.c", "isdevdrive"));
  zxv_export("getsize", zx_import("./os_path.c", "getsize"));
  zxv_export("getmtime", zx_import("./os_path.c", "getmtime"));
  zxv_export("getatime", zx_import("./os_path.c", "getatime"));
  zxv_export("getctime", zx_import("./os_path.c", "getctime"));
  zxv_export("samefile", zx_import("./os_path.c", "samefile"));
  zxv_export("sameopenfile", zx_import("./os_path.c", "sameopenfile"));
  zxv_export("samestat", zx_import("./os_path.c", "samestat"));
}
