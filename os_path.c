#include "path_protocol.h"

static Value single_arg(Value args, const char *key) {
  Value kw;
  size_t n = py_split_args(args, &kw);
  if (n > 1) {
    py_throw("TypeError", "expected one argument");
  }
  py_validate_keywords(kw, n, &key, 1);
  return py_require_arg(args, n, 0, kw, key);
}

/* Resolve a path-like object once. Joining preserves the original kind and
 * normalization scans byte paths directly so high bytes survive unchanged. */
static Value lexical_path(Value path) {
  if (zxv_is_string(path) || py_is_bytes(path)) {
    return path;
  }
  return zx_call(zx_import("ziran/python/os.c", "fspath"), path);
}

static Value lookup_path(Value path) {
  return zxv_is_string(path)
             ? path
             : zx_call(zx_import("ziran/python/os.c", "fsdecode"), path);
}

static zx_value op_join(zx_value ctx, zx_value args) {
  (void)ctx;
  zx_value kw;
  size_t n = py_split_args(args, &kw);
  const char *key = "a";
  py_validate_keywords(kw, n, &key, 1);
  Value first = lexical_path(py_require_arg(args, n, 0, kw, key));
  int binary = py_is_bytes(first);
  Value result = lookup_path(first);
  for (size_t i = 1; i < n; i++) {
    Value raw = lexical_path(zx_get(args, i));
    if (py_is_bytes(raw) != binary) {
      py_throw("TypeError", "Can't mix strings and bytes in path components");
    }
    Value part = lookup_path(raw);
    if (!zx_length(result) || zxv_starts_with(part, zx("/"))) {
      result = part;
    } else {
      result = zx_join(result, zxv_ends_with(result, zx("/")) ? "" : "/", part);
    }
  }
  return binary ? zx_call(zx_import("ziran/python/os.c", "fsencode"), result) : result;
}

static zx_value op_split(zx_value ctx, zx_value args) {
  (void)ctx;
  size_t len = 0;
  char *s = py_cstr(path_text(single_arg(args, "p")), &len);
  size_t slash = len;
  while (slash > 0 && s[slash - 1] != '/') {
    slash--;
  }
  zx_value tail = py_str_n(s + slash, len - slash);
  size_t head_len = slash;
  while (head_len > 0 && s[head_len - 1] == '/') {
    head_len--;
  }
  if (!head_len) {
    head_len = slash;
  }
  zx_value head = head_len == 0 ? __zxv_empty_string() : py_str_n(s, head_len);
  free(s);
  return py_tuple_from_array(zxv_list(head, tail));
}

static zx_value op_basename(zx_value ctx, zx_value args) {
  return zxv_get(op_split(ctx, args), zxv_number(1));
}

static zx_value op_dirname(zx_value ctx, zx_value args) {
  return zxv_get(op_split(ctx, args), zxv_number(0));
}

static zx_value op_splitext(zx_value ctx, zx_value args) {
  (void)ctx;
  size_t len = 0;
  char *s = py_cstr(path_text(single_arg(args, "p")), &len);
  size_t slash = len;
  while (slash > 0 && s[slash - 1] != '/') {
    slash--;
  }
  size_t dot = len;
  for (size_t i = len; i > slash + 1;) {
    i--;
    if (s[i] == '.') {
      int all_dots = 1;
      for (size_t j = slash; j < i; j++) {
        if (s[j] != '.') {
          all_dots = 0;
          break;
        }
      }
      if (!all_dots) {
        dot = i;
        break;
      }
    }
  }
  zx_value root = py_str_n(s, dot);
  zx_value ext = dot < len ? py_str_n(s + dot, len - dot) : __zxv_empty_string();
  free(s);
  return py_tuple_from_array(zxv_list(root, ext));
}

static zx_value op_isabs(zx_value ctx, zx_value args) {
  (void)ctx;
  return zx_bool(zxv_starts_with(path_text(single_arg(args, "s")), zx("/")));
}

static zx_value op_normpath(zx_value ctx, zx_value args) {
  (void)ctx;
  size_t len = 0;
  Value path = lexical_path(single_arg(args, "path"));
  int binary = py_is_bytes(path);
  char *s = binary ? (char *)py_bytes_data(path, &len) : py_cstr(path, &len);
  if (len == 0) {
    free(s);
    return binary ? py_make_bytes((const uint8_t *)".", 1) : zxv_string(".");
  }
  int abs = s[0] == '/';
  int double_slash =
      (len >= 2 && s[0] == '/' && s[1] == '/' && (len == 2 || s[2] != '/'));
  char **stack = (char **)malloc((len + 1) * sizeof(char *));
  size_t *slen = (size_t *)malloc((len + 1) * sizeof(size_t));
  size_t top = 0;
  size_t i = 0;
  while (i < len) {
    while (i < len && s[i] == '/') {
      i++;
    }
    if (i >= len) {
      break;
    }
    size_t st = i;
    while (i < len && s[i] != '/') {
      i++;
    }
    size_t seg = i - st;
    if (seg == 1 && s[st] == '.') {
      continue;
    }
    if (seg == 2 && s[st] == '.' && s[st + 1] == '.') {
      if (top > 0 && !(slen[top - 1] == 2 && stack[top - 1][0] == '.' &&
                       stack[top - 1][1] == '.')) {
        top--;
      } else if (!abs) {
        stack[top] = s + st;
        slen[top++] = seg;
      }
      continue;
    }
    stack[top] = s + st;
    slen[top++] = seg;
  }
  char *out = (char *)malloc(len + 4);
  size_t pos = 0;
  if (abs) {
    out[pos++] = '/';
    if (double_slash) {
      out[pos++] = '/';
    }
  }
  for (size_t k = 0; k < top; k++) {
    if (k > 0) {
      out[pos++] = '/';
    }
    memcpy(out + pos, stack[k], slen[k]);
    pos += slen[k];
  }
  if (pos == 0) {
    out[pos++] = '.';
  }
  out[pos] = 0;
  zx_value res = binary ? py_make_bytes((uint8_t *)out, pos) : py_str_n(out, pos);
  free(out);
  free(stack);
  free(slen);
  free(s);
  return res;
}

/* POSIX paths refer to the same image-local files as open() and pathlib. */
static Value fs_query(const char *op, Value key) {
  return zx_call(zx_import("ziran/python/builtin_io.c", "_filesystem"), zxv_string(op),
                 key);
}

static Value op_identity(Value ctx, Value args) {
  (void)ctx;
  /* POSIX normcase is os.fspath(s), including byte paths. */
  return lexical_path(single_arg(args, "s"));
}

static Value op_splitdrive(Value ctx, Value args) {
  (void)ctx;
  return py_tuple_from_array(zx_list("", path_text(single_arg(args, "p"))));
}

static Value op_splitroot(Value ctx, Value args) {
  (void)ctx;
  Value path = path_text(single_arg(args, "p"));
  int root = 0;
  if (zxv_starts_with(path, zx("/"))) {
    root = zxv_starts_with(path, zx("//")) && !zxv_starts_with(path, zx("///")) ? 2 : 1;
  }
  return py_tuple_from_array(
      zx_list("", zxv_units(path, 0, root), zxv_units_after(path, root)));
}

static Value absolute(Value path) {
  if (!zxv_starts_with(path, zx("/"))) {
    path = op_join(zx_null(), zx_list(fs_query("cwd", zx_null()), path));
  }
  return op_normpath(zx_null(), zx_list(path));
}

static Value op_abspath(Value ctx, Value args) {
  (void)ctx;
  Value path = lexical_path(single_arg(args, "path"));
  if (!py_is_bytes(path)) {
    return absolute(path);
  }
  if (!zx_length(path) || zx_number(zx_get(path, 0)) != '/') {
    Value cwd = zx_call(zx_import("ziran/python/os.c", "getcwdb"));
    path = op_join(zx_null(), zx_list(cwd, path));
  }
  return op_normpath(zx_null(), zx_list(path));
}

static Value op_realpath(Value missing, Value args) {
  Value kw;
  size_t n = py_split_args(args, &kw);
  const char *keys[] = {"filename", "strict"};
  if (n > 2) {
    py_throw("TypeError", "expected at most two arguments");
  }
  py_validate_keywords(kw, n, keys, 2);
  Value path = path_text(py_require_arg(args, n, 0, kw, "filename")),
        strict = py_arg(args, n, 1, kw, "strict", zx_bool(0));
  return zx_call(
      zx_import("ziran/python/builtin_io.c", "_filesystem"), "realpath", path,
      zx_equal(strict, missing) ? zx("ALLOW_MISSING") : zx_bool(zx_truth(strict)));
}

static Value op_expanduser(Value ctx, Value args) {
  (void)ctx;
  Value path = path_text(single_arg(args, "path"));
  if (!zxv_starts_with(path, zx("~"))) {
    return path;
  }
  int i = 1;
  while (i < zx_length(path) && zx_char_code(path, i) != '/') {
    i++;
  }
  if (i > 1 && !zx_equal(zxv_units(path, 1, i - 1), fs_query("env", zx("USER")))) {
    return path;
  }
  Value home = fs_query("home", zx_null());
  if (py_absent(home)) {
    return path;
  }
  int end = (int)zx_length(home);
  while (end > 0 && zx_char_code(home, end - 1) == '/') {
    end--;
  }
  Value expanded = zx_join(zxv_units(home, 0, end), zxv_units_after(path, i));
  return zx_truth(expanded) ? expanded : zx("/");
}

static int var_char(int c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
         c == '_';
}

static Value op_expandvars(Value ctx, Value args) {
  (void)ctx;
  Value path = path_text(single_arg(args, "path")), out = zx_array();
  int n = (int)zx_length(path), last = 0;
  for (int i = 0; i < n;) {
    if (zx_char_code(path, i++) != '$' || i == n) {
      continue;
    }
    int dollar = i - 1, begin = i;
    int braces = zx_char_code(path, i) == '{';
    if (braces) {
      begin = ++i;
      while (i < n && zx_char_code(path, i) != '}') {
        i++;
      }
      if (i == n) {
        i = begin;
        continue;
      }
    } else {
      while (i < n && var_char((int)zx_char_code(path, i))) {
        i++;
      }
      if (i == begin) {
        continue;
      }
    }
    Value name = zxv_units(path, begin, i - begin);
    if (braces) {
      i++;
    }
    Value val = fs_query("env", name);
    if (!py_absent(val)) {
      zxv_append(out, zxv_units(path, last, dollar - last));
      zxv_append(out, val);
      last = i;
    }
  }
  zxv_append(out, zxv_units_after(path, last));
  return py_join(zx(""), out);
}

static Value components(Value path) {
  Value parts = py_split(path, zx("/")), result = zx_array();
  for (int i = 0; i < zx_length(parts); i++) {
    Value item = zx_get(parts, i);
    if (zx_truth(item) && !zx_equal(item, ".")) {
      zxv_append(result, item);
    }
  }
  return result;
}

static int prefix_length(Value a, Value b, int limit) {
  int i = 0;
  while (i < limit && i < zx_length(b) && zx_equal(zx_get(a, i), zx_get(b, i))) {
    i++;
  }
  return i;
}

static Value op_common(Value lexical, Value args) {
  int prefix = zx_truth(lexical);
  Value paths = py_to_array(single_arg(args, prefix ? "m" : "paths"));
  if (!zx_length(paths)) {
    if (prefix) {
      return zx("");
    }
    py_throw("ValueError", "commonpath() arg is an empty sequence");
  }
  Value first = zx_get(paths, 0);
  int sequence = prefix && zxv_is_array(first);
  if (!sequence) {
    first = path_text(first);
  }
  int absolute_path = !prefix && zxv_starts_with(first, zx("/"));
  Value ref = prefix ? first : components(first);
  int len = (int)zx_length(ref);
  for (int i = 1; i < zx_length(paths); i++) {
    Value part = zx_get(paths, i);
    if (!sequence) {
      part = path_text(part);
    }
    if (!prefix) {
      if (absolute_path != zxv_starts_with(part, zx("/"))) {
        py_throw("ValueError", "Can't mix absolute and relative paths");
      }
      part = components(part);
    }
    len = prefix_length(ref, part, len);
  }
  if (prefix && !sequence && len > 0 && len < zx_length(ref) &&
      zx_char_code(ref, len - 1) >= 0xd800 && zx_char_code(ref, len - 1) < 0xdc00) {
    len--;
  }
  Value shared = py_head(ref, len);
  if (prefix) {
    return shared;
  }
  return zx_join(absolute_path ? "/" : "", py_join(zx("/"), shared));
}

static Value op_relpath(Value ctx, Value args) {
  (void)ctx;
  Value kw;
  size_t n = py_split_args(args, &kw);
  const char *keys[] = {"path", "start"};
  if (n > 2) {
    py_throw("TypeError", "expected at most two arguments");
  }
  py_validate_keywords(kw, n, keys, 2);
  Value path = path_text(py_require_arg(args, n, 0, kw, "path")),
        start = py_arg(args, n, 1, kw, "start", zx_null());
  if (!zx_length(path)) {
    py_throw("ValueError", "no path specified");
  }
  Value to = components(absolute(path)),
        from = components(absolute(py_absent(start) ? zx(".") : path_text(start)));
  int shared = prefix_length(from, to, (int)zx_length(from));
  Value parts = zx_array();
  for (int i = shared; i < zx_length(from); i++) {
    zxv_append(parts, zx(".."));
  }
  for (int i = shared; i < zx_length(to); i++) {
    zxv_append(parts, zx_get(to, i));
  }
  return zx_length(parts) ? py_join(zx("/"), parts) : zx(".");
}

/* Predicates suppress filesystem lookup failures. Metadata accessors propagate them. */
static Value predicate_stat(Value request, Value args) {
  (void)args;
  return zxv_call(zx_import("ziran/python/builtin_io.c", "_filesystem"), request);
}

static Value op_predicate(Value op, Value args) {
  Value path = single_arg(args, zx_equal(op, "isdir") ? "s" : "path");
  int accepts_fd =
      zx_equal(op, "isdir") || zx_equal(op, "isfile") || zx_equal(op, "exists");
  if (!accepts_fd || !zxv_is_number(path)) {
    path = lookup_path(path);
  }
  /* Neither junctions nor Dev Drives exist in a POSIX namespace. */
  if (zx_equal(op, "isjunction") || zx_equal(op, "isdevdrive")) {
    return zx_bool(0);
  }
  int link =
      zx_equal(op, "lexists") || zx_equal(op, "islink") || zx_equal(op, "ismount");
  Value query = zx_list(zxv_is_number(path) ? "fstat" : link ? "lstat" : "stat", path);
  Value outcome = zxv_protect(zxv_bind(predicate_stat, query));
  Value st = zx_get(outcome, 1);
  if (!zx_truth(zx_get(outcome, 0))) {
    Value kind = zx_get(st, "kind");
    if (zx_equal(kind, "OSError") || zx_equal(kind, "ValueError") ||
        zx_equal(kind, "FileNotFoundError")) {
      return zx_bool(0);
    }
    zxv_throw(st);
  }
  if (py_absent(st)) {
    return zx_bool(0);
  }
  int kind = ((int)zx_number(zx_get(st, "st_mode"))) & 0170000;
  if (zx_equal(op, "isfile")) {
    return zx_bool(kind == 0100000);
  }
  if (zx_equal(op, "isdir")) {
    return zx_bool(kind == 0040000);
  }
  if (zx_equal(op, "islink")) {
    return zx_bool(kind == 0120000);
  }
  if (zx_equal(op, "ismount")) {
    if (kind != 0040000) {
      return zx_bool(0);
    }
    Value parent = fs_query("lstat", op_join(zx_null(), zx_list(path, "..")));
    return zx_bool(!py_absent(parent) &&
                   (!zx_equal(zx_get(st, "st_dev"), zx_get(parent, "st_dev")) ||
                    zx_equal(zx_get(st, "st_ino"), zx_get(parent, "st_ino"))));
  }
  return zx_bool(1);
}

static Value checked_stat(Value path) {
  Value st = zxv_is_number(path) ? fs_query("fstat", path)
                                 : fs_query("stat", lookup_path(path));
  if (py_absent(st)) {
    if (zxv_is_number(path)) {
      py_throw("OSError", "Bad file descriptor");
    }
    py_throw("FileNotFoundError", "No such file or directory");
  }
  return st;
}

static Value op_stat_field(Value field, Value args) {
  return zx_get(checked_stat(single_arg(args, "filename")), field);
}

static Value op_same(Value op, Value args) {
  int stats = zx_equal(op, "samestat"), fds = zx_equal(op, "sameopenfile");
  const char *keys[] = {stats ? "s1"
                        : fds ? "fp1"
                              : "f1",
                        stats ? "s2"
                        : fds ? "fp2"
                              : "f2"};
  Value kw;
  size_t n = py_split_args(args, &kw);
  if (n > 2) {
    py_throw("TypeError", "expected two arguments");
  }
  py_validate_keywords(kw, n, keys, 2);
  Value a = py_require_arg(args, n, 0, kw, keys[0]),
        b = py_require_arg(args, n, 1, kw, keys[1]);
  if (fds && (!zxv_is_number(a) || !zxv_is_number(b))) {
    py_throw("TypeError", "expected integer file descriptors");
  }
  if (!stats) {
    a = checked_stat(a);
    b = checked_stat(b);
  }
  if (py_absent(zx_get(a, "st_ino")) || py_absent(zx_get(a, "st_dev")) ||
      py_absent(zx_get(b, "st_ino")) || py_absent(zx_get(b, "st_dev"))) {
    py_throw("AttributeError", "expected stat results with st_ino and st_dev");
  }
  return zx_bool(zx_equal(zx_get(a, "st_ino"), zx_get(b, "st_ino")) &&
                 zx_equal(zx_get(a, "st_dev"), zx_get(b, "st_dev")));
}

static void zx_module_init(void) {
  Value missing = zx_object();
  zxv_export("sep", zxv_string("/"));
  zxv_export("altsep", zxv_null());
  zxv_export("extsep", zxv_string("."));
  zxv_export("pathsep", zxv_string(":"));
  zxv_export("curdir", zxv_string("."));
  zxv_export("pardir", zxv_string(".."));
  zxv_export("join", zxv_bind(op_join, zxv_undefined()));
  zxv_export("split", zxv_bind(op_split, zxv_undefined()));
  zxv_export("basename", zxv_bind(op_basename, zxv_undefined()));
  zxv_export("dirname", zxv_bind(op_dirname, zxv_undefined()));
  zxv_export("splitext", zxv_bind(op_splitext, zxv_undefined()));
  zxv_export("isabs", zxv_bind(op_isabs, zxv_undefined()));
  zxv_export("normpath", zxv_bind(op_normpath, zxv_undefined()));
  zxv_export("defpath", zx("/bin:/usr/bin"));
  zxv_export("devnull", zx("/dev/null"));
  zxv_export("supports_unicode_filenames", zx_bool(0));
  zxv_export("ALLOW_MISSING", missing);
  zxv_export("abspath", zxv_bind(op_abspath, zx_null()));
  zxv_export("normcase", zxv_bind(op_identity, zx_null()));
  zxv_export("splitdrive", zxv_bind(op_splitdrive, zx_null()));
  zxv_export("splitroot", zxv_bind(op_splitroot, zx_null()));
  zxv_export("expandvars", zxv_bind(op_expandvars, zx_null()));
  zxv_export("expanduser", zxv_bind(op_expanduser, zx_null()));
  zxv_export("realpath", zxv_bind(op_realpath, missing));
  zxv_export("relpath", zxv_bind(op_relpath, zx_null()));
  zxv_export("commonprefix", zxv_bind(op_common, zx_bool(1)));
  zxv_export("commonpath", zxv_bind(op_common, zx_bool(0)));
  zxv_export("exists", zxv_bind(op_predicate, zx("exists")));
  zxv_export("lexists", zxv_bind(op_predicate, zx("lexists")));
  zxv_export("isdevdrive", zxv_bind(op_predicate, zx("isdevdrive")));
  zxv_export("isjunction", zxv_bind(op_predicate, zx("isjunction")));
  zxv_export("isdir", zxv_bind(op_predicate, zx("isdir")));
  zxv_export("isfile", zxv_bind(op_predicate, zx("isfile")));
  zxv_export("islink", zxv_bind(op_predicate, zx("islink")));
  zxv_export("ismount", zxv_bind(op_predicate, zx("ismount")));
  zxv_export("getsize", zxv_bind(op_stat_field, zx("st_size")));
  zxv_export("getmtime", zxv_bind(op_stat_field, zx("st_mtime")));
  zxv_export("getatime", zxv_bind(op_stat_field, zx("st_atime")));
  zxv_export("getctime", zxv_bind(op_stat_field, zx("st_ctime")));
  zxv_export("samefile", zxv_bind(op_same, zx("samefile")));
  zxv_export("sameopenfile", zxv_bind(op_same, zx("sameopenfile")));
  zxv_export("samestat", zxv_bind(op_same, zx("samestat")));
}
