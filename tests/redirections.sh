. "$(dirname "$0")/lib.sh"

run 'echo first > out; echo second >> out; cat < out'
status 0; stdout 'first\nsecond\n'

run 'echo x > a > b';       status 0; file_is a ''; file_is b 'x\n'
run '> empty';              status 0; file_is empty ''
run 'cat < missing';        status 1; has_stderr missing
run 'echo hi < missing > f'; status 1; stdout ''; no_file f

run 'nosuchcommand_123 > created'
status 127; file_is created ''; has_stderr 'у котика нет такой команды'

run 'echo hi > $UNSET_1';   status 1; has_stderr ambiguous

exit $fail