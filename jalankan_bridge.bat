@echo off
title SmartGrow IoT Bridge (EMQX to Firebase)
color 0A
echo ========================================================
echo   Menjalankan Jembatan Komunikasi SmartGrow IoT...
echo ========================================================
cd /d "%~dp0mqtt_firebase_bridge"
node bridge.js
pause
