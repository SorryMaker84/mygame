"""第 15 关。监听主机写入分数，另一个进程只能从复制状态读取。"""
import subprocess,time
def test(exe,project,folder):
    flags=['-game','-nullrhi','-unattended','-nosound','-NoSplash']
    hostlog=folder/'Host.log'
    peerlog=folder/'Peer.log'
    def start(url,log,extra):
        log.write_text('')
        return subprocess.Popen([exe,project,url,*flags,*extra,f'-abslog={log}'],creationflags=subprocess.CREATE_NO_WINDOW)
    def wait(p,log,key):
        for _ in range(360):
            if key in log.read_text('utf8',errors='replace'):return
            if p.poll() is not None:break
            time.sleep(.5)
        raise RuntimeError(f'{key} missing in {log}')
    host=start('/Engine/Maps/Templates/Template_Default?listen',hostlog,['-port=18761','-LessonHost'])
    try:
        wait(host,hostlog,'listening on port 18761')
        peer=start('127.0.0.1:18761',peerlog,['-LessonPeer'])
        try:wait(peer,peerlog,'Lesson peer PASS')
        finally:
            if peer.poll() is None:peer.terminate()
            peer.wait()
    finally:
        if host.poll() is None:host.terminate()
        host.wait()
    print('Lesson peer PASS')
