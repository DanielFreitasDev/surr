---
name: setTransferTimeout's timeout arrives as TimeoutError in Qt 6.10
description: the reply that blows setTransferTimeout ends with QNetworkReply::TimeoutError, not OperationCanceledError; handling only the cancellation calls the timeout "no network".
type: project
category: gotcha
date: 2026-12-03
---
Whoever handles the timeout of `QNetworkRequest::setTransferTimeout` checks
`TimeoutError` **and** `OperationCanceledError`.

**Problem/Context:** `UpdateChecker` (plan 0.9) mapped only
`OperationCanceledError` to `timeout`, as in earlier Qt versions. In the test
with the fake server taking 3 s and a 1 s timeout, the code came out `network`
("no connection"), the wrong message for the person.

**How to apply:** `reply->error() == QNetworkReply::OperationCanceledError ||
reply->error() == QNetworkReply::TimeoutError` becomes a timeout; the
cancellation made by the code itself (`abort()`) is marked separately, before,
so it is not confused with it.

**Evidence:** `tests/UpdateCheckerTest.cpp`, case
`reportsNetworkProblems(slow)`: red with only the cancellation, green with both,
on Qt 6.10.2 of Kubuntu 26.04 (2026-12-03).
