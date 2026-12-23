from pathlib import Path
import shutil, zipfile
p=Path('package'); p.mkdir(exist_ok=True)
for name in ('register-windows.ps1','install.ps1','uninstall.ps1'):
    shutil.copy2(Path('installer')/name,p/name)
shutil.copy2('README.md',p/'README.md')
shutil.copy2('TEST-RU.md',p/'TEST-RU.md')
with zipfile.ZipFile(p/'ThunderbirdAutoPrint-0.9.1-RC2.xpi','w',zipfile.ZIP_DEFLATED) as z:
    for f in Path('extension').glob('*'):
        if f.is_file(): z.write(f,f.name)
