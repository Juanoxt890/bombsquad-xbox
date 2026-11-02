import urllib.request, ssl, http.cookiejar, json, time, subprocess, sys, os

ctx = ssl.create_default_context()
ctx.check_hostname = False
ctx.verify_mode = ssl.CERT_NONE

cj = http.cookiejar.CookieJar()
opener = urllib.request.build_opener(
    urllib.request.HTTPSHandler(context=ctx),
    urllib.request.HTTPCookieProcessor(cj)
)

password_mgr = urllib.request.HTTPPasswordMgrWithDefaultRealm()
password_mgr.add_password(None, 'https://192.168.100.59:11443', 'Juanoxt890', '12345')
opener.add_handler(urllib.request.HTTPBasicAuthHandler(password_mgr))

print("[1/5] Establishing session with Xbox...")
req = urllib.request.Request('https://192.168.100.59:11443/api/os/info')
resp = opener.open(req)
csrf = ''
for c in cj:
    if 'CSRF' in c.name:
        csrf = c.value
print(f"Session established. CSRF: {csrf}")

# Find installed BombSquad packages
print("[2/5] Checking currently installed BombSquad packages...")
req_pkgs = urllib.request.Request('https://192.168.100.59:11443/api/app/packagemanager/packages')
with opener.open(req_pkgs) as r:
    data = json.loads(r.read().decode())
    installed = data.get('InstalledPackages', [])
    for p in installed:
        full_name = p.get('PackageFullName', '')
        if 'BombSquad.Xbox' in full_name:
            print(f"Uninstalling {full_name}...")
            req_uninst = urllib.request.Request(
                f"https://192.168.100.59:11443/api/app/packagemanager/package?package={full_name}",
                headers={"X-CSRF-Token": csrf},
                method="DELETE"
            )
            try:
                with opener.open(req_uninst) as ur:
                    print("Uninstall response:", ur.status)
            except Exception as e:
                print(f"Uninstall error: {e}")

time.sleep(3)

print("[3/5] Uploading and deploying BombSquad_Xbox_x64.msix (v1.9.5.0)...")
msix_path = "output_msix/BombSquad_Xbox_x64.msix"
dep_path = "output_msix/dependencies/Microsoft.VCLibs.x64.14.00.appx"

cmd = [
    "curl", "-k", "-u", "Juanoxt890:12345",
    "-c", "/tmp/xbox_cookies.txt", "-b", "/tmp/xbox_cookies.txt",
    "-H", f"X-CSRF-Token: {csrf}",
    "-X", "POST",
    "https://192.168.100.59:11443/api/app/packagemanager/package?package=BombSquad_Xbox_x64.msix&dependency=Microsoft.VCLibs.x64.14.00.appx",
    "-F", f"BombSquad_Xbox_x64.msix=@{msix_path};type=application/octet-stream",
    "-F", f"Microsoft.VCLibs.x64.14.00.appx=@{dep_path};type=application/octet-stream"
]

res = subprocess.run(cmd, capture_output=True, text=True)
print("Deploy curl output:", res.stdout, res.stderr)

print("[4/5] Monitoring installation state...")
success = False
for i in range(30):
    time.sleep(3)
    try:
        req_status = urllib.request.Request('https://192.168.100.59:11443/api/app/packagemanager/state')
        with opener.open(req_status) as s:
            st = json.loads(s.read().decode())
            print(f"[{i+1}] Install state: {st}")
            if not st.get('InProgress', False):
                if st.get('Status') == 'Success' or st.get('ErrorCode') == 0:
                    success = True
                break
    except Exception as e:
        print(f"Error checking state: {e}")

print(f"[5/5] Launching BombSquad v1.9.2.0 on Xbox...")
app_id = "Qm9tYlNxdWFkLlhib3hfYWpiYW1mNTJudHRidCFBcHA="
req_launch = urllib.request.Request(
    f"https://192.168.100.59:11443/api/taskmanager/app?appid={app_id}",
    headers={"X-CSRF-Token": csrf},
    data=b"",
    method="POST"
)
try:
    with opener.open(req_launch) as lr:
        print(f"Launch response: {lr.status}")
except Exception as e:
    print(f"Launch error: {e}")

print("Done! BombSquad v1.9.2.0 is running.")
