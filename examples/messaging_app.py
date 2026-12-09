import p2p_uplug

p2p_uplug.Log.init("log.txt")
db = p2p_uplug.Database()
user = p2p_uplug.UserManager()
transport = p2p_uplug.TransportManager(db)
payload = p2p_uplug.PayloadManager(db, transport, user)

if not user.ok:
    pwd = input("Enter password for new user account: ")
    user.init_user(pwd)

def on_payload(msg):
    for i in msg.buffer():
        print(chr(i), end="")
    print()
payload.set_on_payload(on_payload)

db.load()

while True:
    msg = input("msg: ")
    pwd = input("pwd: ")
    if payload.post(msg, pwd) != 0:
        print("wrong pwd")
    else:
        print("msg sent")
