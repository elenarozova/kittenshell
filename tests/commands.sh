
. "$(dirname "$0")/lib.sh"

run 'exit 42';              status 42
run 'exit 256';             status 0
run 'exit 257';             status 1
run 'exit -1';              status 255
run 'exit abc';             status 2
run 'exit 12abc';           status 2
run 'exit 1 2; echo $?';    status 0; stdout '1\n'

run 'pwd';                  status 0; no_stderr

run 'echo hi';              status 0; stdout 'hi\n'; no_stderr
run 'echo -n hi';           status 0; stdout 'hi'; no_stderr
run 'echo a b   c';         status 0; stdout 'a b c\n'
run 'echo -n -n';           status 0; stdout '-n'
run "echo 'a\\nb'";         status 0; stdout 'a\\nb\n'
run "echo '' a";            status 0; stdout ' a\n'


run 'cd /tmp; pwd';         status 0; stdout '/tmp\n'; no_stderr
run 'cd /nope';             status 1; has_stderr 'No such file'
run 'cd a b';               status 1

run 'export 1A=x B=ok';              status 1
run 'export 1A=x B=ok; echo $?';     status 0; stdout '1\n'
run 'export 1A=x B=ok; echo "$B"';   status 0; stdout 'ok\n'

run 'unset 1A B';                    status 1
run 'unset 1A B; echo $?';           status 0; stdout '1\n'
run 'unset 1A B; echo done';         status 0; stdout 'done\n'

run 'env';                  status 0; no_stderr
run 'env extra';            status 1

exit $fail