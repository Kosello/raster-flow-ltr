@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
setlocal EnableExtensions DisableDelayedExpansion
rem Raster Flow LTR 3.44.17 x64. Only the child process inherits these settings.
set "BASE=%~dp0"
set "OSGEO4W_ROOT=%BASE%App"
set "QGIS_HOME=%OSGEO4W_ROOT%\apps\qgis-ltr"
set "DATA=%BASE%Daten"
set "PROFILE=%DATA%\profiles\Raster"
if not exist "%OSGEO4W_ROOT%\bin\qgis-ltr-bin.exe" goto incomplete
if not exist "%QGIS_HOME%\bin\qgis_core.dll" goto incomplete
if not exist "%OSGEO4W_ROOT%\share\proj\proj.db" goto incomplete
if not exist "%PROFILE%\python\plugins\ltr_pilot\ltrjoins.dll" goto incomplete
if not exist "%PROFILE%\QGIS\" mkdir "%PROFILE%\QGIS"
if not exist "%DATA%\Temp\" mkdir "%DATA%\Temp"
if not exist "%DATA%\Temp\" goto readonly
set "TEMP=%DATA%\Temp"
set "TMP=%TEMP%"
set "CPL_TMPDIR=%TEMP%"
set "QGIS_CUSTOM_CONFIG_PATH=%DATA%"
set "QGIS_AUTH_DB_DIR_PATH=%PROFILE%"
set "QGIS_AUTH_DB_URI="
set "QGIS_AUTH_PASSWORD_FILE="
set "QGIS_PLUGINPATH="
set "QGIS_GLOBAL_SETTINGS_FILE="
set "QGIS_OPTIONS_PATH="
set "QGIS_PREFIX_PATH=%QGIS_HOME:\=/%"
set "QGIS_APPLICATION_FULL_NAME=Raster Flow LTR"
set "PYQGIS_STARTUP="
set "PYTHONHOME=%OSGEO4W_ROOT%\apps\Python312"
set "PYTHONEXECUTABLE=%OSGEO4W_ROOT%\bin\python3.exe"
set "PYTHONNOUSERSITE=1"
set "PYTHONDONTWRITEBYTECODE=1"
set "PYTHONUTF8=1"
set "PYTHONSTARTUP="
set "PYTHONUSERBASE=%DATA%\Python"
set "MPLCONFIGDIR=%DATA%\Matplotlib"
set "GISBASE=%OSGEO4W_ROOT%\apps\grass\grass86"
set "GRASS_COMPATIBILITY_TEST=0"
set "GRASS_PYTHON=%PYTHONEXECUTABLE%"
set "GRASS_PROJSHARE=%OSGEO4W_ROOT%\share\proj"
set "GRASS_CONFIG_DIR=%DATA%\GRASS"
set "FONTCONFIG_FILE=%GISBASE%\etc\fonts.conf"
set "PYTHONPATH=%QGIS_HOME%\python;%GISBASE%\etc\python"
set "PATH=%QGIS_HOME%\bin;%OSGEO4W_ROOT%\bin;%OSGEO4W_ROOT%\apps\qt5\bin;%PYTHONHOME%\Scripts;%GISBASE%\lib;%GISBASE%\bin;%SystemRoot%\system32;%SystemRoot%;%SystemRoot%\system32\Wbem"
set "O4W_QT_PREFIX=%OSGEO4W_ROOT:\=/%/apps/Qt5"
set "O4W_QT_BINARIES=%O4W_QT_PREFIX%/bin"
set "O4W_QT_PLUGINS=%O4W_QT_PREFIX%/plugins"
set "O4W_QT_LIBRARIES=%O4W_QT_PREFIX%/lib"
set "O4W_QT_TRANSLATIONS=%O4W_QT_PREFIX%/translations"
set "O4W_QT_HEADERS=%O4W_QT_PREFIX%/include"
set "O4W_QT_DOC=%O4W_QT_PREFIX%/doc"
set "QT_PLUGIN_PATH=%QGIS_HOME%\qtplugins;%OSGEO4W_ROOT%\apps\qt5\plugins"
set "QT_QPA_PLATFORM_PLUGIN_PATH=%OSGEO4W_ROOT%\apps\qt5\plugins\platforms"
set "QML2_IMPORT_PATH=%OSGEO4W_ROOT%\apps\qt5\qml"
set "GDAL_DATA=%OSGEO4W_ROOT%\apps\gdal\share\gdal"
set "GDAL_DRIVER_PATH=%OSGEO4W_ROOT%\apps\gdal\lib\gdalplugins"
set "GDAL_FILENAME_IS_UTF8=YES"
set "PROJ_DATA=%OSGEO4W_ROOT%\share\proj"
set "PROJ_LIB=%PROJ_DATA%"
set "PROJ_USER_WRITABLE_DIRECTORY=%DATA%\PROJ"
set "PDAL_DRIVER_PATH=%OSGEO4W_ROOT%\apps\pdal\plugins"
set "GS_LIB=%OSGEO4W_ROOT%\apps\gs\lib"
set "CURL_CA_BUNDLE=%OSGEO4W_ROOT%\bin\curl-ca-bundle.crt"
set "SSL_CERT_FILE=%CURL_CA_BUNDLE%"
set "SSL_CERT_DIR=%OSGEO4W_ROOT%\apps\openssl\certs"
set "OPENSSL_ENGINES=%OSGEO4W_ROOT%\lib\engines-3"
set "VSI_CACHE=TRUE"
set "VSI_CACHE_SIZE=1000000"
pushd "%BASE%" || goto incomplete
start "Raster Flow LTR" /B "%OSGEO4W_ROOT%\bin\qgis-ltr-bin.exe" --profiles-path "%DATA%" --profile Raster --noversioncheck --nologo %*
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
:incomplete
echo Bitte die ZIP-Datei komplett in einen kurzen lokalen Pfad entpacken.
echo App und Daten muessen neben dieser Startdatei liegen.
pause
exit /b 2
:readonly
echo Bitte einen beschreibbaren Ordner fuer Raster Flow LTR verwenden.
pause
exit /b 3
