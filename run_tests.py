import os,subprocess,sys
from pathlib import Path
p=Path(__file__).resolve().parent
compiler=Path(sys.argv[1]) if len(sys.argv)>1 else Path('g++')
env=os.environ.copy()
if compiler.parent!=Path('.'):env['PATH']=str(compiler.parent)+os.pathsep+env.get('PATH','')
work=p/'test-build';work.mkdir(exist_ok=True)
sources = [p/'src/Battle.cpp'] + [p/'src/lan'/f for f in ('Tcp.cpp','Wire.cpp','Link.cpp','Party.cpp')]
libraries = ['-lws2_32','-liphlpapi'] if os.name=='nt' else ['-pthread']
for name in (sys.argv[2:] or ['original_tests','integration','presentation','multi_enemy','layout','audio','route_map','content','coop']):
    exe=work/(name+'.exe')
    result=subprocess.run([str(compiler),'-std=c++17','-O2','-static','-s','-Wall','-Wextra','-pedantic','-Wno-missing-field-initializers',*map(str,sources),str(p/'tests'/(name+'.cpp')),*libraries,'-o',str(exe)],env=env,capture_output=True,text=True,encoding='utf8',errors='replace')
    print(result.stdout+result.stderr,flush=True)
    if result.returncode or result.stderr:sys.exit(1)
    result=subprocess.run([str(exe)],cwd=work,capture_output=True,text=True,encoding='utf8',errors='replace',timeout=120)
    print(name,result.returncode,result.stdout,result.stderr,flush=True)
    (work/(name+'.json')).write_text(result.stdout,encoding='utf8')
    if result.returncode:sys.exit(result.returncode)
