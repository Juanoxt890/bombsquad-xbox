import urllib.request, ssl, http.cookiejar, json, mimetypes, uuid, time, os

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

# Fetch os info to get CSRF token and session cookies
print("[1/4] Establishing session with Xbox...")
req = urllib.request.Request('https://192.168.100.59:11443/api/os/info')
resp = opener.open(req)
csrf = ''
for c in cj:
    if 'CSRF' in c.name:
        csrf = c.value
print(f"Session established. CSRF: {csrf}")

# Uninstall old package
old_pkg = "BombSquad.Xbox_1.9.0.0_x64__ajbamf52nttbt"
print(f"[2/4] Uninstalling old package {old_pkg}...")
req_uninst = urllib.request.Request(
    f"https://192.168.100.59:11443/api/app/packagemanager/package?package={old_pkg}",
    headers={"X-CSRF-Token": csrf},
    method="DELETE"
)
try:
    with opener.open(req_uninst) as r:
        print("Uninstall response:", r.status, r.read().decode())
except Exception as e:
    print(f"Uninstall notice: {e}")

time.sleep(3)

# Deploy new package
print("[3/4] Uploading and deploying BombSquad_Xbox_x64.msix (151MB)...")
msix_path = "output_msix/BombSquad_Xbox_x64.msix"
dep_path = "output_msix/dependencies/Microsoft.VCLibs.x64.14.00.appx"

# We can use curl for multipart upload as curl handles large streaming uploads very reliably
cmd = f"""curl -k -u "Juanoxt890:12345" -b /tmp/xbox_cookies.txt -c /tmp/xbox_cookies.txt \
  -H "X-CSRF-Token: {csrf}" \
  -X POST "https://192.168.100.59:11443/api/app/packagemanager/package?package=BombSquad_Xbox_x64.msix&dependency=Microsoft.VCLibs.x64.14.00.appx" \
  -F "BombSquad_Xbox_x64.msix=@{msix_path};type=application/octet-stream" \
  -F "Microsoft.VCLibs.x64.14.00.appx=@{dep_path};type=application/octet-stream"
"""

os.system(cmd)
print("\nDeployment request sent. Checking status...")

for i in range(20):
    time.sleep(3)
    try:
        req_status = urllib.request.Request('https://192.168.100.59:11443/api/app/packagemanager/state')
        with opener.open(req_status) as s:
            st = json.loads(s.read().decode())
            print(f"Install state: {st}")
            if not st.get('InProgress', False):
                break
    except Exception as e:
        print(f"Error checking state: {e}")

