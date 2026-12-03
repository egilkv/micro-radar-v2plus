import os
import subprocess

os.chdir("map")
subprocess.run(["make", "-f", "Makefile"], check=True)
