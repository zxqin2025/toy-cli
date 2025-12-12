# Info

A toyyyy cli program, which supports detect pressed key:
- Alt-b/Alt-z/Ctrl-l: move cursor backward a word.
- Alt-f/Alt-x/Ctrl-r: move cursor forward a word.
- Ctrl-w: delete a word before cursor.
- Ctrl-a: move cursor to the begin of line.
- Ctrl-e: move cursor to the end of line.
- Ctrl-u: kill the whole line before cursor.
- Arrow-left: move cursor left a char.
- Arrow-right: move cursor right a char.
- Backspace: delete a char backward.
- Delete: delete a char forward.
- Other Visible char key: just insert to screen.

# TODO

- Tab need to complete more when meet ambiguous keyword.
- Support input cmd node, such as string.
- When not in the end, tab should clear the right part and do complete.
- Support record cmdline history.


## Support for Windows

References:

- https://learn.microsoft.com/zh-cn/windows/console/console-virtual-terminal-sequences.
- https://learn.microsoft.com/zh-cn/windows/win32/vpc/key-sequences
- https://www.cnblogs.com/guorongtao/p/14943003.html

