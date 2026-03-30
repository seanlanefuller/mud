import socket
import time
import sys

def run_test():
    host = "localhost"
    port = 4000
    
    print(f"Connecting to MUD at {host}:{port}...")
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(5)
        s.connect((host, port))
    except Exception as e:
        print(f"Failed to connect: {e}")
        sys.exit(1)

    def send_cmd(cmd):
        print(f"> {cmd}")
        s.sendall(f"{cmd}\n".encode())
        time.sleep(1.0) # Increased for stability
        resp = ""
        while True:
            try:
                data = s.recv(4096).decode(errors='ignore')
                resp += data
                if len(data) < 4096: break
            except socket.timeout:
                break
        return resp

    # 1. Initial login/look
    print("\n--- Testing Login & Look ---")
    time.sleep(1)
    resp = s.recv(4096).decode(errors='ignore') # Welcome message
    print(resp)
    
    resp = send_cmd("look")
    print(resp)
    if "Forest Clearing" not in resp:
        print(f"FAIL: Not in Forest Clearing. Got: {resp}")
        sys.exit(1)

    # 2. Movement
    print("\n--- Testing Movement ---")
    resp = send_cmd("go north")
    if "Dark Cave" not in resp:
        print(f"FAIL: Could not move north to Dark Cave. Got: {resp}")
        sys.exit(1)
    
    resp = send_cmd("go south")
    if "Forest Clearing" not in resp:
        print(f"FAIL: Could not return south. Got: {resp}")
        sys.exit(1)

    # 3. Object Interaction (Examine - Fixing the Segfault!)
    print("\n--- Testing Examine (Segfault fix) ---")
    resp = send_cmd("examine sword")
    if "A rusty sword" not in resp:
        print(f"FAIL: Could not examine sword. Got: {resp}")
        sys.exit(1)
    print("SUCCESS: Examine sword did not crash the server!")

    # 4. World Building
    print("\n--- Testing World Building (dig/create) ---")
    resp = send_cmd("dig east | Beach | A sandy beach.")
    if "Beach" not in resp:
        print(f"FAIL: Could not dig Beach. Got: {resp}")
        sys.exit(1)
        
    resp = send_cmd("create | sandcastle | A small sandcastle.")
    if "sandcastle" not in resp:
        print("FAIL: Could not create sandcastle")
        sys.exit(1)

    # 5. TinyStack Programming
    print("\n--- Testing TinyStack Programming ---")
    resp = send_cmd("program | sandcastle | push \"Crumbles!\" say")
    if "updated" not in resp:
        print("FAIL: Could not program sandcastle")
        sys.exit(1)
        
    resp = send_cmd("use sandcastle")
    if "Crumbles!" not in resp:
        print("FAIL: TinyStack execution failed")
        sys.exit(1)
    print("SUCCESS: TinyStack execution verified!")

    # 6. Cleaning up
    print("\n--- Testing Cleanup ---")
    resp = send_cmd("delete sandcastle")
    if "delete" not in resp:
        print(f"FAIL: Could not delete object. Got: {resp}")
        sys.exit(1)

    print("\n--- All tests passed! ---")
    s.close()

if __name__ == "__main__":
    run_test()
