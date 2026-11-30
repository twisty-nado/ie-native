@call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
@cl /nologo /EHsc /MT /I downloads\debugger-platform\build\native\inc tools\offline_dump.cpp /Fe:downloads\debugger-platform\content\amd64\offline_dump.exe /Fo:downloads\debugger-platform\offline_dump.obj /link downloads\debugger-platform\build\native\lib\amd64\dbgeng.lib
