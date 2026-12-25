from flask import Flask, request, session, redirect, render_template_string
import os, subprocess
app=Flask(__name__)
app.secret_key=os.environ.get("SASHAPBX_SECRET","replace-this-secret-before-production")
PASSWORD=os.environ.get("SASHAPBX_ADMIN_PASSWORD","ChangeMe-Now-123!")
PAGE="""<!doctype html><html lang=ru><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>SashaPBX</title><style>body{font:16px Arial;background:#101827;color:#e8eef8;margin:0}header{padding:22px;background:#17243a}main{max-width:850px;margin:28px auto;padding:0 16px}.card{background:#1b2b44;padding:20px;border-radius:14px;margin:14px 0}input,button{padding:12px;border-radius:8px;border:0;margin:5px}button{background:#4f8cff;color:white}a{color:#8ab4ff}</style><header><h1>SashaPBX</h1>Телефонная платформа на Asterisk</header><main>{% if not auth %}<section class=card><h2>Вход администратора</h2><form method=post><input type=password name=password placeholder='Пароль'><button>Войти</button></form></section>{% else %}<section class=card><h2>Обзор</h2><p>Asterisk: <b>{{status}}</b></p><p>Это ранняя лабораторная версия панели.</p><a href=/logout>Выйти</a></section>{% endif %}</main></html>"""
def status():
 try:
  p=subprocess.run(["asterisk","-rx","core show version"],capture_output=True,text=True,timeout=4)
  return "работает" if p.returncode==0 else "не отвечает"
 except Exception:return "недоступен"
@app.route("/",methods=["GET","POST"])
def home():
 if request.method=="POST" and request.form.get("password")==PASSWORD: session["ok"]=True; return redirect("/")
 return render_template_string(PAGE,auth=session.get("ok",False),status=status())
@app.get("/logout")
def logout(): session.clear(); return redirect("/")
if __name__=="__main__": app.run(host="0.0.0.0",port=8080)
