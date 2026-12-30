# Security policy

## How to report a problem

Use the [private form](https://github.com/GonxKZ/disksense64/security/advisories/new) of GitHub, which only you and the maintainer can read. Please do not open an issue: everybody can read it from the first moment.

Say which version or commit and which system you use, how to reproduce the problem, and what somebody could do with it. If it takes a file, attach it.

One person maintains DiskSense64, so there is no promised date for an answer, and no reward.

## What counts as a security problem

The files that you scan can come from anybody. What matters most is a file, or its name, that makes the program run code or change something that you did not choose, and any file that is deleted while the safety mode is on.

What is already known is in the [guide](guia), in Spanish. The last part of each page, "Qué falta", says what does not work yet.

## Which versions get the fixes

Only the latest [published version](https://github.com/GonxKZ/disksense64/releases). Until there is one, the fixes go to the `master` branch.

## What the safety mode does

It is on until you set the environment variable `DISKSENSE_ALLOW_DELETE` to `1` ([code](../core/safety/safety.cpp), [test](../tests/unit/safety/test_safety.cpp)). [SAFETY_MODE.md](SAFETY_MODE.md), in Spanish, has the details. While it is on, the program does not delete your files:

- The secure delete refuses to start ([code](../core/cleanup/secure_delete.cpp), [test](../tests/unit/cleanup/test_cleanup_safety.cpp)).
- The cleanup moves the files to another folder, the quarantine ([code](../core/cleanup/cleanup.cpp), [test](../tests/unit/cleanup/test_cleanup_safety.cpp)).
- Acting on duplicates does not delete the copies ([code](../core/ops/dedupe.cpp), [test](../tests/unit/ops/test_dedupe_safety.cpp)).

It is not the only barrier. An action that can lose files because of a bug is off until somebody fixes it, also with that variable. The tests of the [console](../tests/cli) and of the [window](../tests/gui) try each one that is off, and check that the files stay as they were. Which ones are off today, and why, is in the pages about [cleanup](guia/limpieza.md) and [duplicates](guia/duplicados.md).
