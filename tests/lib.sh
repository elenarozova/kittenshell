# Путь к бинарнику — первый аргумент. Если не указан — ошибка.
SHELL_BIN=$(realpath "${1:?укажите путь к shell}")

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

fail=0

run() {
    cmd=$1
    rm -rf "$WORK/d"
    mkdir "$WORK/d"
    (cd "$WORK/d" && timeout 5 "$SHELL_BIN" -c "$1" \
        </dev/null >"$WORK/out" 2>"$WORK/err")
    rc=$?
}

bad()        { echo "FAIL: $cmd: $1"; fail=1; }
status()     { [ "$rc" -eq "$1" ] || bad "код $rc, ожидался $1"; }
stdout()     { printf '%b' "$1" | cmp -s - "$WORK/out" || bad "stdout"; }
no_stderr()  { [ ! -s "$WORK/err" ] || bad "лишний stderr"; }
has_stderr() { grep -q -- "$1" "$WORK/err" || bad "в stderr нет: $1"; }
file_is()    { printf '%b' "$2" | cmp -s - "$WORK/d/$1" || bad "файл $1"; }
no_file()    { [ ! -e "$WORK/d/$1" ] || bad "файл $1 не должен существовать"; }