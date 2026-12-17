#!/usr/bin/env python3
"""Export the exact editable SVG references as a vector PDF review book.

Development-only dependencies: reportlab and PyMuPDF. Not part of any product.
"""
import argparse
import io
import json
from pathlib import Path
import fitz
from reportlab.pdfgen import canvas
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

ROOT=Path(__file__).resolve().parents[2]
D=ROOT/'design/exoboot-ui-r02'

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,default=ROOT/'output/pdf/Exoboot-Visual-R02-Design-Catalog.pdf');args=p.parse_args()
    fonts=Path('/usr/share/fonts/truetype/dejavu')
    pdfmetrics.registerFont(TTFont('ExoSans',str(fonts/'DejaVuSans.ttf')))
    pdfmetrics.registerFont(TTFont('ExoSansBold',str(fonts/'DejaVuSans-Bold.ttf')))
    screens=json.loads((D/'screens.json').read_text())['screens']
    page_width,page_height=1360,840
    front=io.BytesIO();c=canvas.Canvas(front,pagesize=(page_width,page_height))
    c.setFillColorRGB(.039,.055,.082);c.rect(0,0,page_width,page_height,fill=1,stroke=0)
    c.setFillColorRGB(.396,.812,1);c.setFont('ExoSansBold',16);c.drawString(64,756,'EXOBOOT / VISUAL SYSTEM / R02')
    c.setFillColorRGB(.894,.918,.949);c.setFont('ExoSansBold',46);c.drawString(64,650,'Единый интерфейс Exoboot')
    c.setFont('ExoSans',23);c.drawString(64,594,f'{len(screens)} экрана и состояния для ревью')
    c.setFillColorRGB(.616,.686,.765);c.setFont('ExoSans',19)
    lines=[
        'Exoboot / Nyx · Zephyr · Companion · Connect · Web / IPMI',
        'IRIS · ASMODEUS · Memory Fabric · Skrillex · Exodus',
        '',
        'Пять глобальных разделов. Три колонки. Общие векторы и темы.',
        'Ресурсы R01 сохранены; макеты остаются редактируемыми SVG.',
        '',
        'Это дизайн-каталог. Данные в макетах синтетические.',
        'Наличие экрана не подтверждает доступность функции в прошивке.',
        'Фактическая реализация и результаты тестов описаны в GUIDE / PARITY / review.',
    ]
    for n,line in enumerate(lines):c.drawString(64,522-n*37,line)
    c.setFont('ExoSans',14);c.drawString(64,70,'Основа: github.com/Garyu-tt/exoboot/pull/274 · актуальный UI: PR244 · 2026-12-17')
    c.linkURL('https://github.com/Garyu-tt/exoboot/pull/274',(64,64,590,88),relative=0)
    c.showPage();c.save()
    book=fitz.open(stream=front.getvalue(),filetype='pdf');toc=[[1,'Exoboot Visual R02',1]]
    previous=None
    for index,spec in enumerate(screens):
        page=book.new_page(width=page_width,height=page_height)
        page.draw_rect(page.rect,fill=(.039,.055,.082),color=None)
        page.insert_font(fontname='ExoSans',fontfile=str(fonts/'DejaVuSans.ttf'))
        page.insert_text((40,40),spec['group']+' / '+spec['title'],fontname='ExoSans',fontsize=19,color=(.894,.918,.949))
        vector=fitz.open(D/spec['file'])
        document=fitz.open(stream=vector.convert_to_pdf(),filetype='pdf')
        page.show_pdf_page(fitz.Rect(40,64,1320,784),document,0,keep_proportion=True)
        page.insert_text((40,815),'DESIGN REFERENCE / SYNTHETIC DATA / '+spec['id'],fontname='ExoSans',fontsize=11,color=(.616,.686,.765))
        page.insert_text((1250,815),f'{index+1:02d} / {len(screens)}',fontname='ExoSans',fontsize=11,color=(.616,.686,.765))
        if spec['group']!=previous:toc.append([1,spec['group'],index+2]);previous=spec['group']
        toc.append([2,spec['title'],index+2])
        vector.close();document.close()
    book.set_toc(toc)
    book.set_metadata(dict(title='Exoboot Visual R02 - editable design references',author='Exoboot',subject='Synthetic design references; runtime evidence is separate'))
    args.output.parent.mkdir(parents=True,exist_ok=True);book.save(args.output,garbage=4,deflate=True)
    book.close();print(json.dumps(dict(file=str(args.output),pages=len(screens)+1,vector=True,physical_evidence=False)))

if __name__=='__main__':main()
