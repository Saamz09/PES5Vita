@echo off
rem Lance PES5 traduit en C (runtime PC) et enregistre le journal dans work\pes5\session.log.
rem F11 dans le jeu : capture d'ecran dans work\pes5\capture_NNNNN.bmp
rem Pour quitter : fermer la fenetre du jeu (ou cette console si le jeu ne repond plus).
cd /d "%~dp0"
set PES5_RUN_WINMAIN=1
echo PES5 (code traduit) en cours... journal : work\pes5\session.log
work\pes5\pes5_pc.exe game\PES5.exe > work\pes5\session.log 2>&1
echo.
echo Termine (code %ERRORLEVEL%). Dernieres lignes du journal :
powershell -NoProfile -Command "Get-Content work\pes5\session.log -Tail 15"
pause
