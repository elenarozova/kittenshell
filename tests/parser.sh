. "$(dirname "$0")/lib.sh"

run "echo ''";              status 0; stdout '\n'
run 'echo a" b"c';          status 0; stdout 'a bc\n'
run "echo 'a|b' \\|";       status 0; stdout 'a|b |\n'
run 'echo abc#def # xyz';   status 0; stdout 'abc#def\n'
run "echo '#' \\#";         status 0; stdout '# #\n'
run 'ls ;';                 status 0
run 'ls &';                 status 0

run 'echo "unterminated';   status 2
run 'echo a &&';            status 2
run 'echo a <<';            status 2
run 'echo x > f ; ; ls';    status 2; no_file f
run '; ls';                 status 2
run 'ls |';                 status 2
run 'ls >';                 status 2
run '& ls';                 status 2
run '| ls';                 status 2

exit $fail