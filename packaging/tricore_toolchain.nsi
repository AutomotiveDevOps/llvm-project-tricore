; Self-extracting archive of the Windows toolchain, written by "make win".
; It unpacks one folder and changes nothing else: no registry keys, no PATH
; entry and no administrator rights. Delete the folder to remove it.
;
;   makensis -DSTAGE=<tree> -DOUTFILE=<exe> -DVERSION=<version> tricore_toolchain.nsi
;
; The .exe takes /S to unpack without a window, and /D=<folder> as the last
; argument, unquoted, to choose another folder.
Unicode true
SetCompressor /SOLID lzma
SetCompressorDictSize 64
Name "TriCore toolchain ${VERSION}"
OutFile "${OUTFILE}"
InstallDir "C:\tricore_toolchain"
RequestExecutionLevel user
; A file that cannot be written stops the extraction with a non-zero exit code.
AllowSkipFiles off
ShowInstDetails nevershow

Page directory
Page instfiles

Section
  SetOutPath "$INSTDIR"
  File /r "${STAGE}\*.*"
SectionEnd
