. "$(dirname "$0")/lib.sh"

run "printf 'a\\nb\\n' | wc -l"; status 0; stdout '2\n'
run 'yes | head -n 1';      status 0; stdout 'y\n'
run 'false | true';         status 0
run 'true | false';         status 1
run 'echo x > m; cd / | cat; cat m'; status 0; stdout 'x\n'
run 'echo a | cat | cat';   status 0; stdout 'a\n'

exit $fail