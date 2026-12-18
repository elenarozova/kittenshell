. "$(dirname "$0")/lib.sh"

run 'export A=hello; echo "$A" '\''$A'\'''; stdout 'hello $A\n'
run 'echo x"$UNSET_1"y';    stdout 'xy\n'
run 'echo "$UNSET_1" end';  stdout ' end\n'
run 'echo $UNSET_1 end';    stdout 'end\n'
run 'false; echo $?';       status 0; stdout '1\n'; no_stderr
run 'true; echo $?';        status 0; stdout '0\n'

exit $fail