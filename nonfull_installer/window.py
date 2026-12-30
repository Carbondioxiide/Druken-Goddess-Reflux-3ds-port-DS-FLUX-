import os
import subprocess
import sys
import tkinter as tk
from pathlib import Path
from queue import Empty,Queue
from threading import Thread
from tkinter import filedialog,messagebox,ttk
from install import NAME,game_archives
ROOT=Path(__file__).resolve().parent
WINDOWS=sys.platform=="win32"
HIDDEN=subprocess.CREATE_NO_WINDOW if WINDOWS else 0
def steam_folder():
 if WINDOWS:
  import winreg
  try:
   with winreg.OpenKey(winreg.HKEY_CURRENT_USER,r"Software\Valve\Steam") as key:
    steam=Path(winreg.QueryValueEx(key,"SteamPath")[0])
  except OSError:
   steam=Path(r"C:\Program Files (x86)\Steam")
 else:
  steam=Path.home()/".local/share/Steam"
 game=steam/"steamapps/common"/NAME
 return str(game) if game.is_dir() else ""
def windows_command(game,output):
 import ctypes
 wsl=str(Path(os.environ["SystemRoot"])/"System32/wsl.exe")
 if not Path(wsl).exists():
  raise ValueError("WSL needs Windows 10 22H2 or Windows 11. Update Windows and try again.")
 base=[wsl,"--cd","~","--exec"]
 probe=subprocess.run(
  base+["true"],
  check=False,
  stdin=subprocess.DEVNULL,
  capture_output=True,
  timeout=45,
  creationflags=HIDDEN,
 )
 if probe.returncode:
  result=ctypes.windll.shell32.ShellExecuteW(
   None,"runas",wsl,"--install -d Ubuntu-24.04", None,1
  )
  if result<=32:
   raise ValueError("WSL setup did not start. Allow the Windows prompt to install Ubuntu.")
  raise ValueError("Finish Ubuntu setup, restart if prompted, then click Make again.")
 def translate(path):
  return subprocess.check_output(
   base+["wslpath","-a","-u",str(path)],creationflags=HIDDEN,encoding="utf-8"
  ).strip()
 return base+["bash",translate(ROOT/"windows.sh"),translate(game),translate(output)]
def build(game,output,events):
 try:
  if WINDOWS:
   events.put("@1 Checking Windows Subsystem for Linux")
   command=windows_command(game,output)
  else:
   command=[sys.executable,"-u",ROOT/"prepare.py",game,"-o",output]
  events.put("> "+subprocess.list2cmdline(command))
  with subprocess.Popen(
   command,
   stdout=subprocess.PIPE,
   stderr=subprocess.STDOUT,
   encoding="utf-8",
   errors="replace",
   creationflags=HIDDEN,
  ) as process:
   for line in process.stdout:
    if line.strip() and line.strip()!="Used lz11 for compression":
     events.put(line.strip())
   if process.wait() or not output.is_file():
    raise ValueError("Build failed. Check the command log.")
  events.put((True, f"Created {output.name}"))
 except (OSError,ValueError,subprocess.SubprocessError) as error:
  events.put((False,str(error)))
class Window(tk.Tk):
 def __init__(self):
  super().__init__()
  self.title("dsflux v087")
  self.minsize(480,300)
  self.columnconfigure(0,weight=1)
  self.rowconfigure(0,weight=1)
  self.protocol("WM_DELETE_WINDOW",self.close)
  self.busy= False
  self.events=Queue()
  self.controls=[]
  self.game=tk.StringVar(value=steam_folder())
  downloads=Path.home()/"Downloads"
  self.output=tk.StringVar(
   value=str((downloads if downloads.is_dir() else Path.home())/"dsflux-v087.cia")
  )
  body=ttk.Frame(self,padding=8)
  body.grid(sticky="nsew")
  body.columnconfigure(0,weight=1)
  body.rowconfigure(4,weight=1)
  for row,title,var,choose in [
   (0,"Steam game folder",self.game,self.folder),
   (2,"Output .cia",self.output,self.destination),
  ]:
   var1=ttk.Label(body,text=title)
   var1.grid(row=row,column=0,sticky="w")
   var2=ttk.Entry(body,textvariable=var,width=60)
   var2.grid(row=row+1,column=0,sticky="ew",pady=(2,8))
   var2.xview_moveto(1)
   var3=ttk.Button(body,text="Browse…",command=choose)
   var3.grid(row=row+1,column=1,sticky="ew",padx=(6,0),pady=(2,8))
   self.controls.extend((var2,var3))
  self.log=tk.Text(body,height=6,width=55,state="disabled")
  self.log.grid(row=4,column=0,columnspan=2,sticky="nsew",pady=(0,6))
  self.status=ttk.Label(body,text="Ready",wraplength=460)
  self.status.grid(row=5,column=0,sticky="w")
  self.percent=tk.StringVar(value="0%")
  ttk.Label(body,textvariable=self.percent).grid(row=5,column=1,sticky="e")
  self.bar=ttk.Progressbar(body,maximum=100)
  self.bar.grid(row=6,column=0,columnspan=2,sticky="ew",pady=(2,8))
  self.make=ttk.Button(body,text="Make",command=self.start)
  self.make.grid(row=7,column=0,columnspan=2,sticky="ew")
  self.controls.append(self.make)
 def folder(self):
  path=filedialog.askdirectory(
   title="Select the folder containing "+NAME+".exe",mustexist=True
  )
  if path:
   self.game.set(str(Path(path)))
 def destination(self):
  path=filedialog.asksaveasfilename(
   title="Save CIA",
   defaultextension=".cia",
   initialfile="dsflux-v087.cia",
   filetypes=[("Nintendo 3DS","*.cia")],
   confirmoverwrite=False,
  )
  if path:
   self.output.set(str(Path(path)))
 def start(self):
  game=Path(self.game.get().strip().strip('"')).expanduser().resolve()
  output=Path(self.output.get().strip().strip('"')).expanduser().resolve()
  try:
   game_archives(game)
  except ValueError as error:
   self.status.configure(text=str(error))
   return
  if output.suffix.lower()!=".cia" or not output.parent.is_dir():
   self.status.configure(text="Choose a .cia file in an existing folder.")
   return
  if output.exists():
   self.status.configure(text="That file already exists. Choose a new name.")
   return
  self.busy= True
  for control in self.controls:
   control.state(["disabled"])
  self.log.configure(state="normal")
  self.log.delete("1.0","end")
  self.log.configure(state="disabled")
  self.progress(0,"Preparing build")
  Thread(target=build,args=(game,output,self.events),daemon=True).start()
  self.after(60,self.update_log)
 def progress(self,value,text):
  self.bar["value"]=value
  self.percent.set(f"{value}%")
  self.status.configure(text=text)
 def update_log(self):
  self.log.configure(state="normal")
  try:
   for _ in range(150):
    event=self.events.get_nowait()
    if isinstance(event,tuple):
     success,text=event
     self.busy= False
     self.progress(100 if success else 0,text)
     for control in self.controls:
      control.state(["!disabled"])
     self.log.insert("end",text+"\n")
     break
    head,_,label=event.partition(" ")
    if head.startswith("@") and head[1:].isdigit():
     self.progress(int(head[1:]),label)
    else:
     self.log.insert("end",event+"\n")
  except Empty:
   pass
  self.log.delete("1.0","end-500lines")
  self.log.see("end")
  self.log.configure(state="disabled")
  if self.busy:
   self.after(60,self.update_log)
 def close(self):
  if self.busy:
   messagebox.showinfo("dsflux","Please wait for the build to finish.")
  else:
   self.destroy()
if __name__=="__main__":
 Window().mainloop()
