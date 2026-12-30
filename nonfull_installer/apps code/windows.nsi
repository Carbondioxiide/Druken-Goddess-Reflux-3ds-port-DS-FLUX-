Unicode true
Name "dsflux v087"
OutFile "${OUTPUT}"
RequestExecutionLevel user
SilentInstall silent
SetCompressor zlib
ManifestDPIAware true

Section
    InitPluginsDir
    SetOutPath "$PLUGINSDIR\dsflux"
    File /r /x __pycache__ "..\installer\*"
    SetCompress off
    File /oname=linux.tar.gz "${LINUX}"
    SetCompress auto
    SetOutPath "$PLUGINSDIR\dsflux\python"
    File /r /x __pycache__ "..\runtime\win\python\*"
    SetOutPath "$PLUGINSDIR\dsflux"
    ClearErrors
    ExecWait '"$OUTDIR\python\pythonw.exe" -E -s -B "$OUTDIR\window.py"' $0
    IfErrors failed
    StrCmp $0 0 done
    failed:
    MessageBox MB_ICONSTOP "Could not open dsflux. Use 64-bit Windows 10 or 11."
    done:
SectionEnd
