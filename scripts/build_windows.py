from pathlib import Path
import subprocess,os,json,shutil,sys
# Preserve an ASCII directory junction if the original path uses non-ASCII
# characters. Older MSVC linkers can misread UTF-8 Ninja response files.
p=Path(os.path.abspath(__file__)).parents[1]
vswhere=Path(os.environ.get('ProgramFiles(x86)','C:/Program Files (x86)'))/'Microsoft Visual Studio/Installer/vswhere.exe'
if not vswhere.exists():raise SystemExit('Install Visual Studio Desktop development with C++ and CMake first.')
vs=Path(subprocess.check_output([str(vswhere),'-latest','-property','installationPath'],text=True).strip())
cmake=vs/'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe';ninja=vs/'Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe'
env=os.environ.copy();raw=subprocess.check_output('"'+str(vs/'Common7/Tools/VsDevCmd.bat')+'" -arch=x86 -host_arch=x64 >nul && set',shell=True)
for line in raw.decode('utf8',errors='replace').splitlines():
    if '=' in line and not line.startswith('='):
        k,v=line.split('=',1);env[k.upper()]=v
build=p/'build-msvc'
env['VSLANG']='1033'
args=['-DEMBER_COCOS_TEST=OFF','-DCMAKE_TRY_COMPILE_CONFIGURATION=Release','-DCMAKE_C_FLAGS_DEBUG=/Od /Ob0','-DCMAKE_CXX_FLAGS_DEBUG=/Od /Ob0','-DCMAKE_CXX_FLAGS=/DWIN32 /D_WINDOWS /GR /EHsc /MD','-DCMAKE_C_FLAGS=/DWIN32 /D_WINDOWS /MD','-DCMAKE_CXX_FLAGS_RELEASE=/O2 /Ob2 /DNDEBUG','-DCMAKE_C_FLAGS_RELEASE=/O2 /Ob2 /DNDEBUG']
subprocess.run([str(cmake),'-S',str(p),'-B',str(build),'-G','Ninja','-DCMAKE_MAKE_PROGRAM='+str(ninja),'-DCMAKE_BUILD_TYPE=Release','-DCMAKE_POLICY_VERSION_MINIMUM=3.5']+args,env=env,check=True)
for folder in ['src','src/lan','Classes','tests','proj.win32','coop/integration','coop/cocos','coop/tests']:
    for source in (p/folder).glob('*.cpp'):os.utime(source,None)
subprocess.run([str(cmake),'--build',str(build),'--parallel','6'],env=env,check=True)
out=build/'bin/EmberPathCocos'
for dll in (p/'Run').glob('*.dll'):shutil.copy2(dll,out/dll.name)
ctest=cmake.with_name('ctest.exe');subprocess.run([str(ctest),'--test-dir',str(build),'--output-on-failure'],env=env,check=True)
print('Built:',out/'EmberPathCocos.exe')
