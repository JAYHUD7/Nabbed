# Puts several test pictures on one sheet, to look at them together. Usage: python dev/sheet.py out.png cols a b c
import sys; from PIL import Image
n=[Image.open(f'out/home/shots/{x}.png').convert('RGB') for x in sys.argv[3:]]; c=int(sys.argv[2]); w,h=n[0].size; r=(len(n)+c-1)//c; s=Image.new('RGB',(w*c,h*r))
for i,x in enumerate(n): s.paste(x,(i%c*w,i//c*h))
k=min(1,2000/(w*c)); s.resize((int(w*c*k),int(h*r*k)),Image.LANCZOS).save(sys.argv[1])
