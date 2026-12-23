# Thunderbird AutoPrint 0.4.0
Windows 10/11, Qt 6.11 Core + Sql, C++20. Build: cmake -S engine -B build; cmake --build build --config Release. Deploy Qt DLLs and sqldrivers/qsqlite.dll with windeployqt; register using installer/register-windows.ps1. Install XPI and configure account and senders.
Queue SQLite persists by content SHA-256 + normalized extension (identical documents across messages are suppressed). A lock serializes native hosts. Every minute the extension drains up to 20 jobs, independently of hourly mail polling. No default printer: job remains queued. Ambiguous Shell failures or interrupted dispatch are never retried automatically. Submitted means Shell accepted, not physical print. Files retained seven days from enqueue time; cleanup on host startup; uncertain and orphan files need manual review. 512 MiB staging cap. No page limit. Existing 0.3 files/history are not imported. No automatic recovery of attachments that failed before enqueue. Do not enable macros; sender allowlist is not authentication. Windows build and actual printing not tested.

## 0.5.0
RU/EN settings, selectable formats, SQLite queue inspection (latest 100), default printer, confirmed manual requeue of retained files. Check connection does not print. Pause takes effect on the next queue cycle. Storage limits unchanged. Windows integration not tested.

## 0.6.0
Pending transfer metadata is stored before native transfer; retries reread the original attachment and verify SHA-256. Deleted/moved messages or changed permissions may prevent recovery. Shell dispatch runs in a separate worker with a 15-second timeout; external applications may continue running, so ambiguous jobs are never automatically retried. Storage 64–4096 MiB and retention 1–90 days configurable via native QSettings. Cleanup uses original enqueue date, on host startup. Office files remain potentially dangerous: disable macros and external content in Office; sender allowlist is not authentication. Physical test print and Windows integration remain pending.

## 0.9.1
GitHub Actions: Windows x64 MSVC and MinGW, Qt 6.11.0, windeployqt, SQLite plugin check, protocol smoke test (disposable CI only, no physical printing). Upload the source directory including .github to GitHub. Download the successful workflow artifact, extract, close Thunderbird, run installer install.ps1 from package, then install XPI manually via Add-ons Manager. Configure hourly mail checking in Thunderbird, mailbox and sender allowlist. Disable Office macros/external content. Test print queues a TXT document; processing requires enabled configured mailbox. It depends on the Windows TXT print handler. Uninstall via uninstall.ps1 and remove extension manually; queue retained. CI has not run here. Qt SDK/tool availability and Windows behavior remain unverified.


Диагностика RC1: см. TEST-RU.md.

## RC2
Ручная печать нового тестового задания немедленно; ручная обработка одного ожидающего задания; журнал операций Native Messaging. См. TEST-RU.md.
