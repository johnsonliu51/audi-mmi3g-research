#!/usr/bin/env python3
"""Simulate PR1 under mksh. No device, mount, actual credential or SH binary is used."""
from pathlib import Path
import hashlib, shutil, subprocess, sys, tempfile, zipfile
if len(sys.argv) not in (2,3):
    raise SystemExit('python3 test_install.py PR1.zip [path/to/mksh]')
shell = sys.argv[2] if len(sys.argv)==3 else 'mksh'
def digest(directory):
    return {p.relative_to(directory):hashlib.sha256(p.read_bytes()).hexdigest()
            for p in directory.rglob('*') if p.is_file()}
def test(t,case):
    sd=t/'card'
    with zipfile.ZipFile(sys.argv[1]) as z:
        for name in z.namelist():
            assert not Path(name).is_absolute() and '..' not in Path(name).parts
            assert 'mfi' not in [s.casefold() for s in Path(name).parts]
        z.extractall(sd)
    persist=t/'persist'
    persist.mkdir()
    root=persist/'mmi-carplay-lab'
    app=root/'menu-r7d'
    stage=root/'.pair-rx1-review1-staging'
    parked=root/'.pair-rx1-review1-disabled'
    lock=t/'lock'
    src=sd/'joint-diag/review/app'
    reference=digest(src)
    job=sd/'joint-diag/run.sh'
    s=job.read_text()
    # Replace only platform and hardware contacts in an isolated temporary copy.
    s=s.replace('/mnt/sdcard10t11',str(sd)).replace('/mnt/efs-persist',str(persist))
    s=s.replace('/fs/tmpfs/mmi-carplay-live.lock',str(lock))
    s=s.replace('$(cd /HBpersistence && pwd -P)',str(persist))
    s=s.replace('$(uname -s)','QNX').replace('$(uname -m)','HB_SH7785')
    s=s.replace('$(cat /dev/shmem/sw_trainname.txt)','wrong' if case=='firmware' else 'HN+_CN_AU3G_K0742')
    s=s.replace('USB=/mnt/efs-system/etc/umass-enum.cfg','USB=/dev/null')
    s=s.replace('if usb_ok;','if usb_ok;')
    s=s[:s.index('usb_ok()')]+'usb_ok() { '+('false' if case=='usb' else 'true')+'; }\n'+s[s.index('quit_review()'):]
    s=s.replace('"$TOOLS/review-space" ||',('false' if case=='space' else 'true')+' ||')
    s=s.replace('"$SYNC" --sync','false' if case=='flush' else 'true')
    for d in ['SRC','APP','STAGE']:
        s=s.replace('"$'+d+'/receiver/mmi-carplay-live" --check-platform',
                    'false' if d=='STAGE' and case=='runtime' else 'true')
    s=s.replace('"$KSH" "$TOOLS/provision-mfi.sh" "$SD"','false')
    s=s.replace('"$KSH" "$APP/receiver/run-live.sh"','echo simulated')
    if case=='activation':
        s=s.replace('mv "$STAGE" "$APP"','false')
    job.write_text(s)
    def call(action,expected=0):
        (sd/'ACTION.txt').write_bytes((action+'\r\n').encode())
        r=subprocess.run([shell,job,sd],capture_output=True,timeout=15)
        logs=sorted((sd/'joint-diag/logs').glob('*/review.txt'))
        assert r.returncode==expected,(case,action,r.returncode,r.stderr,
                                        logs[-1].read_text() if logs else '')
        if expected!=65:
            assert (sd/'REVIEW-RESULT.txt').read_text().splitlines()[-1].endswith('exit='+str(expected))
        assert lock.exists()==(case=='busy')
    if case=='normal':
        call('CHECK')
        assert not root.exists()
        call('INSTALL')
        assert digest(app)==reference
        call('VERIFY')
        call('INSTALL')
        call('RUN')
        call('DISABLE')
        assert not app.exists() and digest(parked)==reference
        call('RESTORE')
        assert digest(app)==reference
        call('REMOVE',71)
        call('DISABLE')
        marker=root/'user-data'
        marker.write_text('preserve')
        call('REMOVE')
        assert marker.read_text()=='preserve' and not app.exists() and not parked.exists()
    elif case in ['firmware','busy','usb','space','payload','extra','link','bad_action','legacy','stage_conflict','runtime','activation','flush','wrong_root']:
        if case=='busy':lock.mkdir()
        if case=='payload':(src/'receiver/mmi-carplay-live').write_text('broken')
        if case=='extra':(src/'unexpected').write_text('unknown')
        if case=='link':
            p=src/'launch.sh'
            p.rename(t/'launch')
            p.symlink_to(t/'launch')
        if case=='legacy':
            app.mkdir(parents=True)
            (app/'legacy').write_text('keep')
        if case=='stage_conflict':
            stage.mkdir(parents=True)
            (stage/'enabled').write_text('bad')
        if case=='wrong_root':root.symlink_to(t/'other')
        expected={'firmware':65,'busy':67,'usb':12,'space':72,'payload':69,'extra':69,
                  'link':69,'bad_action':64,'legacy':71,'stage_conflict':71,'runtime':65,
                  'activation':74,'flush':74,'wrong_root':71}[case]
        call('UNKNOWN' if case=='bad_action' else 'INSTALL',expected)
        if case=='legacy':assert (app/'legacy').read_text()=='keep'
        else:assert not app.exists()
        if case in ['firmware','usb','busy','space','payload','bad_action','extra','link']:assert not root.exists()
    elif case=='resume':
        stage.mkdir(parents=True)
        shutil.copy(src/'launch.sh',stage)
        (root/'.pair-rx1-review1-part').write_text('unfinished')
        call('INSTALL')
        assert digest(app)==reference
    elif case=='changed':
        call('INSTALL')
        (app/'unknown').write_text('keep')
        for action in ['VERIFY','DISABLE','INSTALL','RUN']:call(action,71)
        assert (app/'unknown').read_text()=='keep'
    elif case=='import_failure':
        call('INSTALL')
        call('PROVISION',76)
        assert digest(app)==reference
    elif case=='parked':
        call('INSTALL')
        call('DISABLE')
        call('INSTALL',71)
        (parked/'launch.sh').write_text('changed')
        call('REMOVE',71)
        assert (parked/'launch.sh').exists()
    elif case=='remove_resume':
        call('INSTALL')
        call('DISABLE')
        trash=root/'.pair-rx1-review1-removing'
        parked.rename(trash)
        (trash/'launch.sh').unlink()
        call('REMOVE')
        assert not trash.exists()
    else:raise AssertionError(case)
cases='normal firmware busy usb space payload extra link bad_action legacy stage_conflict runtime activation flush wrong_root resume changed import_failure parked remove_resume'.split()
for label in cases:
    with tempfile.TemporaryDirectory() as temp:
        test(Path(temp),label)
        print(label,'OK')
print(len(cases),'simulated scenarios passed')
