# SQLite

- Version: 3.55.0, or the one of the system from 3.30 on
- Origin: <https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip>, SHA3-256 `d1ae05ff834bde94ce8d795034d3727ea12fae09711b96703539ba580b824214`
- License: blessing, because its authors gave the code to the public domain: <https://www.sqlite.org/copyright.html>
- Used by: the file index (`core/index`), and through it by both programs.

There is no copy of the code here. [`cmake/sqlite.cmake`](../../cmake/sqlite.cmake) uses the library of the system. If
it is not installed, as when building for Windows, it downloads the file above, checks its hash and builds it into the
programs.

To change the version, take the address and the hash from <https://www.sqlite.org/download.html> and read what changed
in <https://www.sqlite.org/changes.html>. The first two lines of this file have to say the same as the recipe.

Instead of a licence, its source has this blessing:

> May you do good and not evil.
> May you find forgiveness for yourself and forgive others.
> May you share freely, never taking more than you give.
