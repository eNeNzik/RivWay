"""Project-scoped stdio MCP. No sockets or arbitrary Python input."""
import json,sys,os,subprocess,shutil
from pathlib import Path
root=Path(__file__).resolve().parents[1]
tools=root/'Tools'
blend=root/'Art/Vehicles/Sprint.blend'
editor=Path.home()/'Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
installed=sorted((Path.home()/'AppData/Local/Programs/Blender Foundation').glob('*/blender.exe'))
blender=os.environ.get('BLENDER_EXE') or shutil.which('blender') or (str(installed[-1]) if installed else '')
commands={'blender_status':'Check Blender and RivWay paths.',
          'blender_export':'Export the saved Sprint.blend to vehicle FBXs and verify scale.',
          'blender_sync':'Export the saved Sprint.blend and import the meshes into RivWay. Close RivWay Editor first.'}

def execute(name):
    if name=='blender_status':
        return dict(blender=blender,available=Path(blender).is_file(),source=str(blend),ready=blend.is_file() and editor.is_file())
    if name not in commands:raise ValueError('Unknown tool')
    (root/'Saved').mkdir(exist_ok=True)
    log=root/'Saved/BlenderSync.log'
    with log.open('wb') as stream:
        def run(args):
            subprocess.run(args,cwd=root,stdout=stream,stderr=subprocess.STDOUT,check=True,
                           creationflags=subprocess.CREATE_NO_WINDOW,timeout=240,stdin=subprocess.DEVNULL)
        run([blender,'--background','--factory-startup','--disable-autoexec','-t','2',blend,
             '--python-exit-code','1','-P',tools/'export_vehicle.py'])
        if name=='blender_sync':
            run([editor,root/'RivWay.uproject','-run=pythonscript','-script='+str(tools/'import_vehicle.py'),
                 '-unattended','-nullrhi','-nosound','-NoP4','-NoShaderCompile','-NoLiveCoding',
                 '-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=0','-stdout','-FullStdOutLogOutput'])
    text=log.read_text(errors='replace')
    if 'ROUNDTRIP' not in text or (name=='blender_sync' and 'RIVWAY_IMPORT_PASS' not in text):
        raise RuntimeError('Validation failed: '+str(log))
    return dict(success=True,log=str(log))

def dispatch(req):
    method=req['method']
    if method=='initialize':
        return {'protocolVersion':req['params']['protocolVersion'],'capabilities':{'tools':{}},
                'serverInfo':{'name':'rivway-blender','version':'1.0.0'}}
    if method=='ping':return {}
    if method=='tools/list':
        return {'tools':[dict(name=k,description=v,inputSchema={'type':'object','properties':{},'additionalProperties':False}) for k,v in commands.items()]}
    if method!='tools/call':raise ValueError('Unsupported method')
    params=req['params']
    if params.get('arguments'):raise ValueError('No arguments supported')
    try:
        result=execute(params['name'])
        return {'content':[{'type':'text','text':json.dumps(result)}]}
    except Exception as e:
        return {'isError':True,'content':[{'type':'text','text':str(e)}]}

if __name__=='__main__':
    if len(sys.argv)==2:
        print(execute(sys.argv[1]))
    else:
        for line in sys.stdin:
            response={'jsonrpc':'2.0','id':None}
            try:
                req=json.loads(line)
                if 'id' not in req:continue
                response['id']=req['id']
                response['result']=dispatch(req)
            except Exception as e:
                response['error']={'code':-32602,'message':str(e)}
            print(json.dumps(response),flush=True)
