#!/usr/bin/env python3
"""Render editable, exact SVG design references; never hardware evidence."""
from pathlib import Path
import html
import json
import math
import re
import textwrap
import xml.etree.ElementTree as ET

ROOT=Path(__file__).resolve().parents[2]
D=ROOT/'design/exoboot-ui-r02'
TOKENS=json.loads((D/'tokens.json').read_text())
ROUTES=json.loads((D/'generated/routes.json').read_text())['roots']
OUT=D/'screens'

def e(value):return html.escape(str(value),quote=True)

class Canvas:
    def __init__(self,w=1280,h=720,theme='obsidian'):
        self.w,self.h=w,h;self.p=TOKENS['palettes'][theme];self.items=[]
        self.rect(0,0,w,h,'base')
    def color(self,c):return self.p.get(c,c)
    def rect(self,x,y,w,h,c='surface',r=0,stroke=None,opacity=1):
        self.items.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{self.color(c)}" opacity="{opacity}"'+(f' stroke="{self.color(stroke)}"' if stroke else '')+'/>')
    def line(self,x1,y1,x2,y2,c='border',width=1):
        self.items.append(f'<path d="M{x1} {y1} L{x2} {y2}" fill="none" stroke="{self.color(c)}" stroke-width="{width}"/>')
    def text(self,s,x,y,size=16,c='text',weight=400,anchor='start'):
        self.items.append(f'<text x="{x}" y="{y}" fill="{self.color(c)}" font-size="{size}" font-weight="{weight}" text-anchor="{anchor}" font-family="Inter,Segoe UI,Arial,sans-serif">{e(s)}</text>')
    def paragraph(self,s,x,y,width=700,size=14,c='muted',maxlines=4):
        for i,t in enumerate(textwrap.wrap(s,width=max(12,int(width/(size*.56))))[:maxlines]):self.text(t,x,y+i*(size*1.55),size,c)
    def icon(self,name,x,y,size=24,c='accent',brand=False):
        source=ROOT/('design/exoboot-vector-r01/svg/'+('brand/' if brand else 'ui/')+name+'.svg')
        if name=='connect-app':source=ROOT/'tools/exoboot/connect/assets/connect.svg'
        if (D/'assets/ui'/f'{name}.svg').exists():source=D/'assets/ui'/f'{name}.svg'
        if not source.exists():source=ROOT/'design/exoboot-vector-r01/svg/ui/folder.svg'
        # Flatten the SVG viewport into an explicit transform. This preserves
        # geometry in browser, PDF and SVG renderers (including nested-viewBox
        # implementations that otherwise ignore the x/y positioning).
        svg=ET.fromstring(source.read_text())
        vx,vy,vw,vh=map(float,svg.attrib.get('viewBox','0 0 24 24').split())
        scale=min(size/vw,size/vh);tx=x+(size-vw*scale)/2-vx*scale;ty=y+(size-vh*scale)/2-vy*scale
        attrs=' '.join(f'{k}="{e(v.replace("currentColor",self.color(c)))}"' for k,v in svg.attrib.items() if k not in ['width','height','viewBox','x','y'])
        body=''.join(ET.tostring(child,encoding='unicode').replace('ns0:','').replace(':ns0','').replace('currentColor',self.color(c)) for child in svg if child.tag.rsplit('}',1)[-1]!='title')
        self.items.append(f'<g transform="translate({tx:g} {ty:g}) scale({scale:g})" {attrs}>{body}</g>')
    def button(self,text,x,y,w=160,primary=False,disabled=False):
        self.rect(x,y,w,42,'surface' if disabled else ('accent' if primary else 'base'),6,'border' if not primary else None)
        self.text(text,x+w/2,y+26,13,'muted' if disabled else ('base' if primary else 'text'),550,'middle')
    def toggle(self,x,y,on=True,disabled=False):
        self.rect(x,y,38,22,'border' if disabled or not on else 'accent',11)
        self.rect(x+(20 if on else 4),y+4,14,14,'muted' if disabled else ('base' if on else 'text'),7)
    def metric(self,label,value,x,y,w=350):
        self.text(label,x,y,13,'muted');self.text(value,x+w,y,15,'text',550,'end');self.line(x,y+18,x+w,y+18)
    def graph(self,x,y,w=320,h=90,c='mint',empty=False):
        for i in range(1,4):self.line(x,y+h*i/4,x+w,y+h*i/4)
        if empty:self.text('Нет измерений',x+w/2,y+h/2,13,'muted',400,'middle');return
        pts=[(x+i*w/35,y+h*.6-math.sin(i*.33)*h*.14-math.sin(i*.87)*h*.04-i*h*.006)for i in range(36)]
        path='M'+' L'.join(f'{a:.2f} {b:.2f}' for a,b in pts)
        self.items.append(f'<path d="{path}" stroke="{self.color(c)}" stroke-width="2" fill="none" stroke-linecap="round"/>')
    def finish(self):
        return f'<svg xmlns="http://www.w3.org/2000/svg" width="{self.w}" height="{self.h}" viewBox="0 0 {self.w} {self.h}" role="img"><title>Exoboot R02 · design reference · synthetic data</title>'+''.join(self.items)+'</svg>\n'

DETAILS={
 'EXO_PAGE_BOOT':('Профили загрузки',[('Skrillex Linux','Профиль доступен при объявленном провайдере'),('Payload','Существующая конфигурация'),('Другие источники','Список от устройства')]),
 'EXO_PAGE_VIRTUAL':('Виртуальная платформа',[('Образы и носители','Штатный каталог устройства'),('Гостевая среда','Недоступна без провайдера'),('Виртуальные USB-устройства','Поддержка не подтверждена')]),
 'EXO_PAGE_HARDWARE':('Оборудование',[('Процессор','Частоты и температура'),('Память','Наблюдаемые объёмы и состояние'),('Питание','Измерения батареи')]),
 'EXO_PAGE_TOOLS':('Накопители',[('SD-карта','Информация и штатные инструменты'),('eMMC','Состояние устройства'),('emuMMC','Существующая конфигурация')]),
 'EXO_PAGE_DIAGNOSTICS':('Диагностика',[('Телеметрия','Последние наблюдения'),('Журнал операций','Ошибки и подтверждённые результаты'),('Экспорт','Отчёт без ключей и токенов')]),
 'EXO_PAGE_POWER':('Питание',[('Перезапуск','Требуется явное подтверждение'),('Выключение','Требуется явное подтверждение'),('Состояние питания','Из текущего сеанса')]),
 'EXO_PAGE_USB':('Интерфейсы',[('USB','Найденные штатные устройства'),('Wi-Fi','Недоступно без сетевого провайдера'),('Bluetooth','Только объявленные возможности')]),
 'EXO_PAGE_MANAGEMENT':('Удалённое управление',[('IPMI / KVM','Экран и разрешённый ввод'),('Текущий сеанс','Доступ и владелец USB'),('Возможности','Результат согласования')]),
 'EXO_PAGE_SETUP':('Система',[('Оформление','Единая тема устройства'),('Язык','Русский / English'),('Companion','Локальные настройки компьютера')]),
 'EXO_PAGE_SECURITY':('Безопасность',[('Гостевой режим','Без загрузки ключа владельца'),('Ключ владельца','Импорт существующего ключа'),('Доверенные компьютеры','Требуется контракт сопряжения')]),
 'EXO_PAGE_MAINTENANCE':('Обслуживание',[('Обновления A/B','Проверка архива и явная установка'),('Восстановление','Доступные штатные пути'),('Сведения о сборке','Подтверждённые версии')]),
 'EXO_PAGE_ABOUT':('О платформе',[('Exoboot','Версия оболочки и происхождение ресурсов'),('Компоненты','Только зарегистрированные владельцы'),('Лицензии','Исходники и уведомления')])
}

def shell(c,root_index=0,selected=None,title=None,subtitle=None,status='USB · сеанс владельца'):
    w,h=c.w,c.h;rail=112;middle=282;x=rail+middle+34;y=124;right=w-x-36
    c.rect(0,0,w,48,'chrome');c.line(0,48,w,48);c.icon('back',16,12,24,'muted');c.text(ROUTES[root_index]['ru'],58,30,13,'muted');c.rect(w-374,22,6,6,'muted' if status!='USB · сеанс владельца' else 'mint',3);c.text(status,w-356,30,12,'muted');c.icon('zephyr',w-64,10,28,'mint',True)
    c.rect(0,48,rail,h-48,'chrome');c.rect(rail,48,middle,h-48,'surface');c.line(rail,48,rail,h);c.line(rail+middle,48,rail+middle,h)
    zone=(h-48)/5
    for n,r in enumerate(ROUTES):
        top=48+n*zone
        if n==root_index:c.rect(0,top+15,3,zone-30,'accent')
        c.icon(r['icon'],rail/2-25,top+zone/2-38,50,'accent' if n==root_index else 'muted');c.text(r['ru'],rail/2,top+zone/2+34,12,'accent' if n==root_index else 'muted',550 if n==root_index else 400,'middle')
    c.text('РАЗДЕЛЫ',rail+24,83,10,'muted',600);c.text(ROUTES[root_index]['ru'],rail+24,115,21,'text',600)
    rows=ROUTES[root_index]['children'];chosen=next((r for r in rows if r['id']==selected),rows[0] if rows else None)
    for n,r in enumerate(rows):
        top=146+n*88
        if r==chosen:c.rect(rail+12,top,middle-24,80,'active');c.rect(rail+12,top,2,80,'accent')
        c.icon(r['icon'],rail+24,top+20,25,'accent' if r==chosen else 'muted');c.text(r['ru'],rail+62,top+31,14,'accent' if r==chosen else 'text',550);c.paragraph(r['ruDescription'],rail+62,top+52,middle-86,11,maxlines=2)
        if r!=chosen:c.line(rail+24,top+79,rail+middle-24,top+79)
    if not rows:
        for n,(a,b) in enumerate([('Сеанс','Подключено'),('Доступ','Владелец'),('Тема','Синхронизирована'),('Среда','Exoboot')]):c.metric(a,b,rail+24,173+n*62,middle-48)
    c.line(rail+24,h-116,rail+middle-24,h-116);c.text('Фокус — сведения',rail+24,h-86,12,'muted');c.text('A / Enter — открыть',rail+24,h-64,12,'muted');c.text('F6  Следующая колонка',rail+24,h-28,11,'muted')
    title=title or (chosen['ru'] if chosen else 'Консоль — в центре внимания.')
    subtitle=subtitle or (chosen['ruDescription'] if chosen else 'Состояние, доступ и полезные сведения в одном месте.')
    c.text((chosen['route'] if chosen else ROUTES[root_index]['route']).replace('/',' / ').upper(),x,83,10,'muted',600);c.text(title,x,127,30,'text',600);c.paragraph(subtitle,x,157,right,14,maxlines=2);c.line(x,187,w-36,187)
    c.line(x,h-48,w-36,h-48);c.text('DESIGN REFERENCE · SYNTHETIC DATA · R02',x,h-22,10,'muted',550);c.text('↑↓  Выбрать     A  Открыть     B  Назад',w-36,h-22,11,'muted',400,'end')
    return x,216,right,h-286

def render_standard(spec):
    c=Canvas(spec.get('width',1280),spec.get('height',720),spec.get('theme','obsidian'))
    state=spec.get('state','ready')
    x,y,w,h=shell(c,spec.get('root',0),spec.get('route'),spec.get('title'),spec.get('subtitle'),CONNECTIONS[state][0] if spec.get('kind')=='connection' else 'USB · сеанс владельца')
    kind=spec.get('kind','route');state=spec.get('state','ready')
    if kind=='home':
        c.icon('exoboot',x,y,90,'accent',True);c.text('Exoboot',x+118,y+45,42,'text',600);c.text('Версия устройства · из текущего сеанса',x+120,y+73,13,'muted')
        for n,(a,b) in enumerate([('Подключение','USB · авторизованный сеанс'),('Заряд батареи','Нет поля в проверенном MEAPI'),('Температура SoC','42 °C · демонстрационное значение'),('Накопители','Сведения от зарегистрированного провайдера')]):c.metric(a,b,x,y+126+n*48,w)
        c.button('Открыть IPMI',x,y+342,172,True);c.button('Диагностика',x+186,y+342,160)
    elif kind=='theme':
        c.text('Тема устройства',x,y+8,20,'text',600);c.text('Preview · revision 42 → 43 · демонстрационный сеанс',x,y+36,12,'muted')
        for n,col in enumerate(['#65CFFF','#8DE1D3','#BCAFE8','#F0C79F']):c.rect(x+n*58,y+66,38,38,col,19)
        c.text('Акцент',x,y+143,14);c.rect(x+250,y+118,166,44,'surface',6,'border');c.text('#65CFFF',x+267,y+146,14,'accent')
        c.text('Плавные переходы',x,y+202,14);c.toggle(x+w-44,y+185,True);c.line(x,y+226,x+w,y+226)
        c.text('Источник темы',x,y+265,13,'muted');c.text('Консоль · подтверждённая версия',x+w,y+265,13,'text',500,'end')
        if state=='conflict':c.paragraph('Тема изменена другим редактором. Ваш черновик сохранён отдельно; перечитайте актуальную версию перед повторным применением.',x,y+308,w,13,'warning',3)
        else:c.paragraph('Предварительный просмотр не заменяет сохранённую конфигурацию. Отмена возвращает предыдущую подтверждённую тему.',x,y+308,w,13,maxlines=2)
        c.button('Сохранить',x,y+370,145,True, state=='conflict');c.button('Отмена',x+158,y+370,120);c.button('Восстановить',x+291,y+370,155)
    elif kind=='update':
        steps=['Архив','Проверка','Согласие','Установка']
        for n,s in enumerate(steps):c.text(str(n+1).zfill(2),x+n*w/4,y+8,11,'accent' if n<3 else 'muted',600);c.text(s,x+n*w/4,y+32,13);c.line(x+n*w/4,y+48,x+(n+1)*w/4-16,y+48,'accent' if n<3 else 'border',2)
        c.icon('update',x,y+84,34);c.text('exoboot-update.zip',x+52,y+104,19,'text',550);c.text('SHA-256 и CRC · проверка совместимости',x+52,y+129,12,'muted')
        c.metric('Назначение','Неактивный слот B',x,y+181,w);c.metric('Текущий подтверждённый слот','A',x,y+226,w)
        c.rect(x,y+270,20,20,'base',3,'accent');
        if state in ['consent','installing']:c.icon('check',x+1,y+271,18,'accent')
        c.paragraph('Я принимаю риск отсутствия загрузки и готов самостоятельно перезапустить консоль при зависании.',x+34,y+285,w-34,13,'text',2)
        c.paragraph('Согласие действует для этого архива и сеанса. Оно не заменяет проверки целостности и не гарантирует автоматический откат.',x,y+337,w,12,maxlines=2)
        if state=='installing':c.rect(x,y+391,w,4,'border',2);c.rect(x,y+391,w*.42,4,'accent',2);c.text('Передача · 42% · иллюстрация состояния',x,y+421,12,'accent')
        else:c.button('Установить в слот B',x,y+389,205,True,state!='consent');c.button('Выбрать архив',x+219,y+389,170)
    elif kind=='telemetry':
        for n,(label,value,col) in enumerate([('Температура SoC','42 °C','mint'),('Частота CPU','1020 MHz','accent'),('Питание батареи','−3.8 W','#BCAFE8')]):
            top=y+n*119;c.text(label,x,top+18,14,'muted');c.text(value if state!='empty' else '—',x,top+55,30,'text',550);c.graph(x+240,top,w-240,82,col,state=='empty');c.line(x,top+102,x+w,top+102)
        c.button('Экспорт CSV',x,y+373,160);c.text('60 наблюдений · пример, не измерение консоли',x+182,y+398,12,'muted')
    elif kind=='remote':
        c.rect(x,y,w,min(h-77,w*9/16),'chrome',0,'border');c.icon('kvm',x+w/2-28,y+80,56,'muted');c.text('Удалённый экран',x+w/2,y+175,22,'text',550,'middle');c.text('Кадр отображается только из текущего сеанса',x+w/2,y+207,13,'muted',400,'middle');c.button('Взять управление',x,y+min(h-77,w*9/16)+16,182,True);c.text('Просмотр · ввод освобождается при уходе',x+204,y+min(h-77,w*9/16)+42,12,'muted')
    elif kind=='connection':
        info=CONNECTIONS[state];c.icon(info[2],x,y+8,52,'warning' if state in ['denied','error'] else 'accent');c.text(info[0],x,y+100,25,'text',600);c.paragraph(info[1],x,y+138,w,15,maxlines=3)
        c.metric('Транспорт','USB / существующий loopback IPMI',x,y+231,w);c.metric('Доступ','Гость' if state=='guest' else 'По подтверждённому сеансу',x,y+281,w)
        c.text('Гостевой режим',x,y+340,14);c.toggle(x+w-42,y+323,state=='guest');c.button(info[3],x,y+382,205,True)
    elif kind=='module':
        c.icon(spec['icon'],x,y+8,56);c.text(spec['module'],x+80,y+34,27,'text',600);c.text('Поставщик состояния · возможности среды',x+80,y+62,13,'muted')
        c.paragraph(spec['summary'],x,y+128,w,15,maxlines=3)
        for n,(a,b) in enumerate([('Владелец',spec['module']),('Доступность','Нет квалифицированного удалённого провайдера'),('Действия','Отключены до согласования возможностей')]):c.metric(a,b,x,y+224+n*52,w)
        c.button('Сведения о зависимости',x,y+398,240)
    elif kind=='components':
        c.text('Строка параметра',x,y+10,16,'text',550);c.text('Краткое пояснение и состояние остаются рядом',x,y+34,12,'muted');c.toggle(x+w-42,y+8,True);c.line(x,y+57,x+w,y+57)
        c.text('Яркость',x,y+95,14);c.text('70%',x+w,y+95,14,'accent',550,'end');c.rect(x,y+119,w,4,'border',2);c.rect(x,y+119,w*.7,4,'accent',2);c.rect(x+w*.7-8,y+113,16,16,'accent',8)
        c.text('Выбор значения',x,y+180,14);c.button('Автоматически  ›',x+w-202,y+152,202);c.line(x,y+211,x+w,y+211)
        c.text('Недоступный параметр',x,y+252,14,'muted');c.text('Причина указана до попытки действия',x,y+276,12,'muted');c.toggle(x+w-42,y+234,False,True)
        c.button('Основное действие',x,y+326,210,True);c.button('Отмена',x+224,y+326,120);c.button('Недоступно',x+358,y+326,145,False,True)
    else:
        title,rows=DETAILS[spec['route']]
        for n,(name,helptext) in enumerate(rows):
            top=y+n*96;c.icon(['folder','info','settings'][n],x,top+10,26,'accent' if n==0 else 'muted');c.text(name,x+44,top+27,17,'text',550);c.paragraph(helptext,x+44,top+52,w-44,13,maxlines=2);c.line(x,top+79,x+w,top+79)
        c.paragraph('Выбор показывает сведения. Выполнение доступно только отдельным действием через исходный интерфейс владельца.',x,y+320,w,13,maxlines=2);c.button('Открыть выбранный пункт',x,y+384,250,True)
    return c

CONNECTIONS={
 'waiting':('Ожидание устройства','Подключите USB. Ожидание — обычное состояние; никакие ключи или команды пока не используются.','usb','Настройки подключения'),
 'discovered':('Устройство обнаружено','Windows видит интерфейс Exoboot. Проверка доступа и готовности ещё не завершена.','device','Открыть сведения'),
 'checking':('Проверка подключения','Проверяем существующий локальный шлюз. Не показываем выдуманный процент готовности.','sync','Отменить ожидание'),
 'access':('Требуется доступ','Нужен существующий ключ владельца. Первичное сопряжение на консоли требует отдельного штатного контракта.','key','Открыть сведения о доступе'),
 'denied':('Доступ отклонён','Авторизация не подтверждена. Автоматические попытки остановлены до явного действия владельца.','lock','Проверить доступ'),
 'guest':('Гостевой режим','Ключ владельца не загружается. Доступны только действительно разрешённые публичные сведения.','security','Параметры гостевого режима'),
 'ready':('Веб-интерфейс готов','Подтверждён текущий сеанс существующего шлюза. Перед открытием адрес и состояние проверяются повторно.','check','Открыть Exoboot'),
 'reconnecting':('Переподключение','Данные предыдущего сеанса больше не считаются текущими. Команды не повторяются автоматически.','refresh','Открыть состояние'),
 'disconnected':('Устройство отключено','Локальные настройки сохранены. Получим актуальное состояние после нового подключения.','disconnect','Найти устройство'),
 'busy':('Сеанс занят','Устройством управляет другой клиент. Подключение USB не перехватывается.','session','Открыть сведения'),
 'unsupported':('Версия не поддерживается','Обнаружение не доказывает поддержку текущего контракта. Обновление не запускается автоматически.','warning','Сведения о совместимости'),
 'error':('Ошибка соединения','Соединение не завершилось. Журнал содержит причину без ключей и токенов.','error','Повторить явно'),
 'gateway':('Шлюз не запущен','Connect не создаёт второй USB-сеанс. Укажите адрес уже работающего штатного шлюза.','ipmi','Настройки шлюза'),
 'paused':('Наблюдение приостановлено','Приложение остаётся в трее. Новые проверки запускаются только после возобновления.','pause','Продолжить'),
 'offline':('Автономный просмотр','Транспорт отключён. Этот режим предназначен для проверки интерфейса без устройства.','offline','Открыть настройки')
}
CONNECTIONS.update({
 'multiple':('Найдено несколько устройств','Метаданные USB не выбирают владельца сеанса. Проверьте список интерфейсов и состояние штатного шлюза.','device','Список устройств'),
 'demo':('Демонстрационный источник','Шлюз публикует синтетические данные. Они не подтверждают подключение, авторизацию или возможности физической консоли.','info','Сведения об источнике'),
 'session':('Ожидание сеанса','Шлюз отвечает, но текущий сеанс устройства не подтверждён. Одной видимости USB недостаточно для готовности.','session','Состояние шлюза'),
 'frame-wait':('Ожидание первого кадра','Текущий сеанс шлюза готов. Удалённый экран ожидает первый кадр; старое изображение не показывается как новое.','kvm','Открыть Exoboot')
})

def render_connect(spec):
    c=Canvas(460,560,spec.get('theme','obsidian'));info=CONNECTIONS[spec['state']]
    c.rect(0,0,460,50,'chrome');c.icon('connect-app',20,11,28,'accent',True);c.text('Exoboot Connect',62,32,16,'text',600);c.icon('close',416,15,20,'muted')
    c.icon(info[2],28,83,46,'warning' if spec['state'] in ['denied','error'] else 'accent');c.text(info[0],28,174,24,'text',600);c.paragraph(info[1],28,207,402,14,maxlines=4)
    c.line(28,314,432,314);c.metric('Устройство','Exoboot Remote',28,351,404);c.metric('Адрес шлюза','127.0.0.1:8765',28,396,404);c.text('Гостевой режим',28,446,13);c.toggle(390,430,spec['state']=='guest')
    c.button(info[3],28,477,270,True);c.button('Настройки',310,477,122)
    c.text('DESIGN REFERENCE · '+spec['state'].upper(),28,546,9,'muted')
    return c

def render_zephyr(spec):
    c=render_standard({'kind':'home'});runtime=spec.get('mode')=='runtime'
    if runtime:
        c.rect(0,0,1280,720,'#000000',opacity=.45);x=854;y=0;w=426;h=720;c.rect(x,y,w,h,'chrome');c.line(x,0,x,720)
        c.icon('zephyr',x+26,24,38,'mint',True);c.text('Zephyr',x+80,52,24,'text',550);c.icon('close',x+w-50,32,22,'muted');c.text('Capture + HOME',x+26,91,12,'muted')
        for n,(label,ic) in enumerate([('Система','device'),('Модули','folder'),('Подключения','connections'),('Настройки','settings')]):
            yy=128+n*81;c.rect(x+16,yy,w-32,72,'active' if n==0 else 'chrome');c.icon(ic,x+30,yy+20,28,'mint' if n==0 else 'muted');c.text(label,x+78,yy+42,16,'text',550);c.icon('chevron-right',x+w-46,yy+26,18,'muted')
        c.text('Состояние текущей среды',x+26,518,13,'muted');c.metric('Поставщики','По возможностям хоста',x+26,558,w-52);c.paragraph('Разрешение работающей ОС не меняется. Закрытие возвращает прежний фокус; новый Exoboot не запускается.',x+26,611,w-52,13,maxlines=4)
    else:
        c.rect(0,48,1280,672,'#000000',opacity=.55);c.rect(0,48,1280,368,'chrome');c.line(0,416,1280,416)
        c.icon('zephyr',32,67,34,'mint',True);c.text('Zephyr',82,92,21,'text',550);c.icon('close',1224,73,24,'muted')
        for n,(label,ic) in enumerate([('Система','device'),('Модули','folder'),('Подключения','connections'),('Настройки','settings')]):
            xx=32+n*304;c.icon(ic,xx+34,130,28,'mint' if n==0 else 'muted');c.text(label,xx+78,152,16,'mint' if n==0 else 'text',550)
            if n==0:c.line(xx,176,xx+280,176,'mint',2)
        for n,(ic,label,val) in enumerate([('usb','IPMI','Авторизованный сеанс'),('temperature','Температура','42 °C · пример'),('brightness','Яркость','По возможностям устройства')]):
            xx=38+n*410;c.icon(ic,xx,214,32);c.text(label,xx+50,231,16,'text',550);c.text(val,xx+50,257,13,'muted')
        c.line(32,287,1248,287);c.text('Шторка сохраняет три колонки, выбранный пункт и прокрутку.',38,326,15,'muted');c.text('B / Esc / свайп вверх — закрыть',38,376,12,'muted')
    return c

def render_mobile(spec):
    c=Canvas(390,844,spec.get('theme','obsidian'));c.rect(0,0,390,48,'chrome');c.icon('back',12,13,22,'muted');c.text('Подключения',48,30,12,'muted');c.rect(263,23,5,5,'muted',3);c.text('Нет связи',277,30,11,'muted');c.line(0,48,390,48)
    c.rect(0,48,76,796,'chrome');c.line(76,48,76,844)
    for n,r in enumerate(ROUTES):
        yy=48+n*159.2;c.icon(r['icon'],22,yy+49,32,'accent' if n==3 else 'muted');c.text(r['ru'],38,yy+111,9,'accent' if n==3 else 'muted',500,'middle')
        if n==3:c.rect(0,yy+24,2,111,'accent')
    x=96;w=274
    if spec.get('state')=='list':
        c.text('ПОДКЛЮЧЕНИЯ',x,87,10,'muted',600);c.text('Устройство',x,128,25,'text',600)
        for n,(ic,a,b) in enumerate([('usb','USB','Найденные устройства'),('ipmi','IPMI','Встроенный удалённый экран'),('security','Доступ','Режим и разрешения')]):
            yy=173+n*98;c.icon(ic,x,yy+8,24,'accent' if n==0 else 'muted');c.text(a,x+39,yy+26,15,'text',550);c.paragraph(b,x+39,yy+48,w-50,12,maxlines=2);c.line(x,yy+79,x+w,yy+79)
        c.text('Выбор сохраняется при возврате',x,733,11,'muted');c.paragraph('На узком экране список и сведения показываются последовательно.',x,764,w,12,maxlines=3)
    else:
        c.text('USB / СОСТОЯНИЕ',x,87,10,'muted',600);c.icon('usb',x,124,44);c.text('Ожидание',x,211,27,'text',600);c.text('устройства',x,245,27,'text',600);c.paragraph('Подключите консоль по USB. Обнаружение и доступ проверяются отдельно.',x,287,w,14,maxlines=4)
        c.line(x,396,x+w,396);c.text('Гостевой режим',x,438,14);c.toggle(x+w-42,422,True);c.paragraph('Ключ владельца не загружается. Запись настроек недоступна.',x,477,w,12,maxlines=3);c.button('Найти устройство',x,565,w,True);c.button('Настройки',x,621,w);c.paragraph('Адаптивный дизайн Companion. Это макет узкой компоновки, не Android-сборка.',x,748,w,11,maxlines=3)
    c.text('DESIGN REFERENCE · SYNTHETIC',x,828,8,'muted');return c

def render_dialog(spec):
    c=render_standard({'kind':'route','root':2,'route':'EXO_PAGE_POWER'});c.rect(0,0,1280,720,'#000000',opacity=.62);x=408;y=162;w=464
    c.rect(x,y,w,396,'chrome',12,'border');c.icon(spec.get('icon','warning'),x+32,y+28,36,'warning');c.text('ПОДТВЕРЖДЕНИЕ',x+32,y+95,10,'warning',600);c.text(spec['title'],x+32,y+139,25,'text',600);c.paragraph(spec['body'],x+32,y+186,w-64,15,maxlines=5);c.button('Отмена',x+32,y+315,151);c.button(spec.get('action','Подтвердить'),x+197,y+315,235,True)
    return c

def render_notification(spec):
    c=Canvas(760,430);c.text('Exoboot Connect · уведомления',28,44,24,'text',600);c.text('Состояние подтверждается перед открытием интерфейса',28,75,13,'muted')
    c.rect(28,112,704,204,'chrome',12,'border');c.icon('connect-app',52,136,40,'accent',True);c.text('Exoboot Connect',110,154,13,'muted');c.text('Устройство подключено',110,187,22,'text',600);c.paragraph('Нажмите уведомление, чтобы вернуться в Connect. Кнопка «Открыть Exoboot» отдельно проверит актуальность сеанса.',110,220,580,14,maxlines=3)
    c.text('Трей',28,360,14,'muted');
    for n,(ic,label) in enumerate([('usb','Ожидание'),('sync','Проверка'),('check','Готово'),('warning','Внимание')]):c.icon(ic,110+n*152,340,28,'mint' if n==2 else 'muted');c.text(label,150+n*152,360,11,'muted')
    c.text('DESIGN REFERENCE · NIF_INFO fallback · click restores Connect · synthetic state',28,408,10,'muted');return c

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    screens=[dict(id='exoboot-home',group='Exoboot',title='Главная',kind='home')]
    for n,r in enumerate(ROUTES):
        for item in r['children']:screens.append(dict(id='exoboot-'+item['id'].removeprefix('EXO_PAGE_').lower(),group='Exoboot',title=item['ru'],root=n,route=item['id'],kind='route'))
    screens += [dict(id='companion-theme-'+s,group='Companion',title='Редактор темы · '+s,root=4,route='EXO_PAGE_SETUP',kind='theme',state=s)for s in ['preview','conflict']]
    screens += [dict(id='companion-update-'+s,group='Companion',title='Обновление · '+s,root=4,route='EXO_PAGE_MAINTENANCE',kind='update',state=s)for s in ['verified','consent','installing']]
    screens += [dict(id='companion-telemetry-'+s,group='Companion',title='Телеметрия · '+s,root=2,route='EXO_PAGE_DIAGNOSTICS',kind='telemetry',state=s)for s in ['ready','empty']]
    screens += [dict(id='companion-connection-'+s,group='Companion',title=info[0],root=3,route='EXO_PAGE_USB',kind='connection',state=s)for s,info in CONNECTIONS.items()]
    screens += [dict(id='companion-ipmi',group='Companion',title='Встроенная IPMI',root=3,route='EXO_PAGE_MANAGEMENT',kind='remote'),dict(id='components',group='Components',title='Компоненты и состояния',root=4,route='EXO_PAGE_SETUP',kind='components')]
    screens += [dict(id='zephyr-'+m,group='Zephyr',title='Zephyr · '+m,kind='zephyr',mode=m)for m in ['drawer','runtime']]
    screens += [dict(id='connect-'+s,group='Connect',title=info[0],kind='connect',state=s)for s,info in CONNECTIONS.items()]
    modules=[('IRIS','iris','Независимые контракты композиции, владения буферами и завершения кадра. Рисунок не подтверждает аппаратный scanout или VSync.'),('ASMODEUS','asmodeus','Регуляторы доступны только при подтверждённом поставщике и разрешениях. Изменение напряжения или governor через этот макет невозможно.'),('Memory Fabric','memory-fabric','Инспектор памяти использует зарегистрированные сведения. Обычный объём DRAM не подменяет контракт Memory Fabric.'),('Skrillex','skrillex','Профиль, его совместимость и явный запуск остаются у существующего boot provider. Низкоуровневая часть не изменяется.'),('Exodus','exodus','Настройки и каталог принадлежат существующей оболочке Exodus. Запуск требует её исходного подтверждённого пути.')]
    screens += [dict(id='module-'+ic,group='Modules',title=name,kind='module',root=2,route='EXO_PAGE_HARDWARE',module=name,icon=ic,summary=summary)for name,ic,summary in modules]
    screens += [dict(id='companion-daylight',group='Companion',title='Светлая тема',kind='home',theme='daylight',width=1440,height=900)]
    screens += [dict(id='companion-mobile-'+s,group='Companion',title='Узкий экран · '+s,kind='mobile',state=s)for s in ['list','detail']]
    screens += [dict(id='power-confirmation',group='Components',title='Перезапустить консоль?',kind='dialog',body='Консоль может отключиться. Команда будет отправлена один раз в текущем подтверждённом сеансе. Изменение сеанса отменяет действие.',action='Перезапустить'),dict(id='trust-revoke-confirmation',group='Components',title='Отозвать доверие?',kind='dialog',icon='security',body='Целевое представление для поддерживаемого провайдера. Выбранному компьютеру потребуется новое сопряжение. Остальные сеансы не затрагиваются.',action='Отозвать доверие'),dict(id='connect-notification-tray',group='Connect',title='Уведомление и трей',kind='notification')]
    for spec in screens:
        renderers={'connect':render_connect,'zephyr':render_zephyr,'mobile':render_mobile,'dialog':render_dialog,'notification':render_notification}
        canvas=renderers.get(spec['kind'],render_standard)(spec)
        (OUT/(spec['id']+'.svg')).write_text(canvas.finish())
        spec['file']='screens/'+spec['id']+'.svg';spec['width']=canvas.w;spec['height']=canvas.h;spec['evidence']='design-reference-only';spec['data']='synthetic-or-unavailable'
    phase_screens={'OfflinePreview':'offline','Paused':'paused','Checking':'checking','WaitingForDevice':'waiting','DeviceDetected':'discovered','MultipleDevices':'multiple','GatewayUnavailable':'gateway','GatewayError':'error','AccessDenied':'denied','Unsupported':'unsupported','Demonstration':'demo','GuestObservation':'guest','WaitingForSession':'session','Reconnecting':'reconnecting','Ready':'ready'}
    core=(ROOT/'tools/exoboot/connect/include/connect/core.hpp').read_text()
    actual={s.strip() for s in re.search(r'enum class Phase\s*\{([^}]+)',core).group(1).split(',') if s.strip()}
    if actual!=set(phase_screens):raise ValueError('Connect phase inventory changed; review the state catalog')
    data={'schema':'exoboot.design.screens/1','screens':screens,'connectPhaseScreens':phase_screens,'connectReadyWithoutFrame':'frame-wait'}
    (D/'screens.json').write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n')
    template=D/'web/catalog.template.html'
    if template.exists():
        (D/'catalog.html').write_text(template.read_text().replace('@@SCREEN_DATA@@',json.dumps(data,ensure_ascii=False).replace('</','<\\/')))
    print(json.dumps({'screens':len(screens),'vector':True,'hardwareEvidence':False}))

if __name__=='__main__':main()
