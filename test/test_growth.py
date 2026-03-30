import socket
import time
import sys

def test_growth():
    host = 'localhost'
    port = 4000
    
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.connect((host, port))
        
        def wait_prompt():
            data = b""
            while b"> " not in data:
                chunk = s.recv(1024)
                if not chunk: break
                data += chunk
            return data.decode()

        print("Waiting for initial prompt...")
        print(wait_prompt())
        
        print("Harvesting...")
        s.sendall(b"harvest berry bush\n")
        print(wait_prompt())
        
        print("Taking berry...")
        s.sendall(b"take berry\n")
        print(wait_prompt())
        
        print("Extracting seed...")
        s.sendall(b"extract berry\n")
        print(wait_prompt())
        
        print("Planting...")
        s.sendall(b"plant berry seed\n")
        print(wait_prompt())
        
        print("Checking for sprout...")
        s.sendall(b"look\n")
        output = wait_prompt()
        print(output)
        
        if "sprout" not in output:
            print("FAILURE: Sprout not found after planting.")
            sys.exit(1)
            
        print("Waiting for growth (35 seconds)...")
        start_time = time.time()
        while time.time() - start_time < 35:
            # Periodically send look to keep connection active and check output
            s.sendall(b"look\n")
            output = wait_prompt()
            if "berry bush" in output and "matures" in output:
                print("GROWTH WITNESSED!")
                break
            time.sleep(5)
            
        s.sendall(b"look\n")
        final_output = wait_prompt()
        print(final_output)
        
        if "berry bush" in final_output:
            print("GROWTH SUCCESSFUL!")
        else:
            print("FAILURE: Growth did not occur.")
            sys.exit(1)
            
        print("ALL GROWTH TESTS PASSED!")
        s.close()
        
    except Exception as e:
        print(f"Error: {e}")
        sys.exit(1)

if __name__ == "__main__":
    test_growth()
