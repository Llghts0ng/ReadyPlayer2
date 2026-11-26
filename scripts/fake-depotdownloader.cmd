@echo off
rem A stand-in for DepotDownloader (test only, launcher L6b): it asks the Steam Guard e-mail question exactly as
rem DepotDownloader 3.4.0 does (on its error stream, without a new line, then reads one line), then answers on its normal
rem stream and ends with an error. Use: set RP2_DEPOTDOWNLOADER=C:\ReadyPlayer2\scripts\fake-depotdownloader.cmd before
rem starting the launcher, then SIGN IN with any name and password. Nothing is sent anywhere.
echo Connecting to Steam3... Done!
echo Logging 'tester' into Steam3...
<nul set /p "=STEAM GUARD! Please enter the auth code sent to the email at t***@example.invalid: " 1>&2
set /p CODE=
echo Fake DepotDownloader received the code "%CODE%".
echo Failed to authenticate with Steam: this is the test stand-in 1>&2
exit /b 1
