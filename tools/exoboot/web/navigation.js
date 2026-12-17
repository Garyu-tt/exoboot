/* SPDX-License-Identifier: GPL-2.0-only
 * Presentation only. Existing console.js owns the one network/input session.
 * Selection/hover never invoke device actions or fetch owner state.
 */
"use strict";
(() => {
  const $=id=>document.getElementById(id), $$=q=>[...document.querySelectorAll(q)];
  const model=window.ExobootRoutes;
  if(!model || model.roots.length!==5)throw Error("Missing reviewed route inventory");
  let language="en", current=model.roots[0], selected=null, shadeReturn=null, confirmResolve=null;
  const memory=new Map(), detailScroll=new Map(), rootButtons=new Map();
  const copy={
    workspace:["WORKSPACE","РАЗДЕЛЫ"],localObserver:["Local observer","Локальный просмотр"],focusHelp:["Focus to inspect · Enter to open","Фокус — сведения · Enter — открыть"],nextColumn:["Next column","Следующая колонка"],
    platform:["One platform. Your control.","Одна платформа. Ваше управление."],consoleVersion:["Console version","Версия консоли"],connection:["Connection","Подключение"],source:["Source","Источник"],access:["Access","Доступ"],themeAuthority:["Theme","Тема"],
    localPalette:["Local Obsidian · owner theme unavailable","Локальная тема · тема консоли недоступна"],homeTruth:["Availability comes from the current device session. Missing firmware fields stay unavailable.","Доступность определяется текущим сеансом устройства. Отсутствующие данные прошивки не подменяются."],
    openRemote:["Open remote display","Открыть удалённый экран"],viewTelemetry:["View telemetry","Открыть телеметрию"],remoteDisplay:["Remote display","Удалённый экран"],inputHelp:["Keyboard and pointer controls","Управление клавиатурой и мышью"],inputKeys:["WASD / FHTG sticks · arrows D-pad · J/K/U/I A/B/X/Y · Q/E L/R · Z/C ZL/ZR · Enter/Backspace +/−. Leaving the display releases input.","WASD / FHTG — стики · стрелки — D-pad · J/K/U/I — A/B/X/Y · Q/E — L/R · Z/C — ZL/ZR · Enter/Backspace — +/−. Уход с экрана освобождает ввод."],
    session:["Local USB session","Локальный USB-сеанс"],frameId:["Frame ID","Кадр"],frameAge:["Frame age","Возраст кадра"],captureTime:["Capture time","Время захвата"],payloadSize:["Payload size","Размер данных"],worker:["Worker","Состояние шлюза"],capabilities:["Capabilities","Возможности"],
    powerDescription:["Power actions use the existing authenticated gateway. They require a current frame and an explicit confirmation; a command is never retried automatically.","Команды питания используют существующий авторизованный шлюз. Нужны актуальный кадр и отдельное подтверждение. Автоматического повтора команды нет."],hardwareTelemetry:["Hardware telemetry","Телеметрия устройства"],displayRefresh:["Display refresh","Обновление вида"],exportCsv:["Export CSV","Экспорт CSV"],telemetryExplanation:["Last 60 observations in this browser. Refresh reads the gateway cache; it does not alter sensor sampling. Battery net power is not total system power.","Последние 60 наблюдений в этом браузере. Читается кэш шлюза; частота опроса датчиков не меняется. Мощность батареи не равна мощности всей системы."],
    providerUnavailable:["Device interface unavailable","Интерфейс устройства недоступен"],preservedRoutes:["This existing Exoboot route is preserved. Its settings remain with the device owner; the browser does not create a second copy.","Существующий маршрут Exoboot сохранён. Настройки остаются у владельца функции; браузер не создаёт независимую копию."],useKvm:["Open the supported KVM view","Открыть доступный KVM"],
    accessBoundary:["Access and trust","Доступ и доверие"],browserScope:["Browser scope","Доступ браузера"],deviceAuth:["Device authorization","Авторизация устройства"],workerOwnsKey:["Existing authenticated USB worker","Существующий авторизованный USB-сеанс"],enrollment:["New computer pairing","Сопряжение нового ПК"],notAvailable:["Not available in this firmware contract","Отсутствует в этом контракте прошивки"],securityExplanation:["The browser never receives the device key. A separate login form cannot create console trust. Trusted-computer and revoke actions stay unavailable until the owner provides them.","Браузер не получает ключ устройства. Форма входа не создаёт доверие консоли. Управление доверенными компьютерами и отзывом ждёт штатного контракта владельца."],
    presentation:["Interface","Интерфейс"],appearance:["Appearance","Оформление"],localOnly:["This browser only · no device configuration is changed","Только этот браузер · без изменения настроек устройства"],language:["Language","Язык"],syncTheme:["Follow console theme","Тема как на консоли"],themeMissing:["This public gateway has no owner theme endpoint.","Этот публичный шлюз не предоставляет тему владельца."],editorBoundary:["The console Theme Editor owns the saved theme. Supported changes from the console or Companion are observed here through the same negotiated gateway session. Choosing a local appearance turns follow off; this browser never writes the console theme.","Тему сохраняет Theme Editor консоли. Поддерживаемые изменения с консоли или Companion поступают через тот же согласованный сеанс шлюза. Выбор локального оформления отключает синхронизацию; браузер не изменяет тему консоли."],
    versionTruth:["R03 identifies this interface revision, not the firmware installed on the console.","R03 — версия этого интерфейса; версия установленной прошивки определяется отдельно."],localFoot:["Local observer · no external services","Локальный просмотр · без внешних сервисов"],select:["Select","Выбрать"],open:["Open","Открыть"],back:["Back","Назад"],system:["System","Система"],modules:["Modules","Модули"],connections:["Connections","Подключения"],settings:["Settings","Настройки"],localPaletteShort:["Local palette","Локальная палитра"],brightness:["Brightness","Яркость"],providerRequired:["Requires device provider","Нужен интерфейс устройства"],shadeBoundary:["The drawer preserves your current view. Runtime Zephyr keeps its separate right-side overlay and Capture + HOME shortcut.","Шторка сохраняет текущий экран. В работающей ОС Zephyr остаётся справа и открывается Capture + HOME."],confirmAction:["CONFIRM ACTION","ПОДТВЕРЖДЕНИЕ"],confirmPower:["The console may disconnect. This command will be sent once to the current session.","Консоль может отключиться. Команда будет отправлена один раз в текущем сеансе."],cancel:["Cancel","Отмена"],confirm:["Confirm","Подтвердить"]
  };
  const messages={"Offline":"Нет подключения","Connected":"Подключено","USB offline":"USB отключён","No session":"Нет сеанса","No frame":"Нет кадра","Waiting for connection":"Ожидание подключения","Waiting for frame":"Ожидание кадра","Device disconnected":"Устройство отключено","Gateway unavailable":"Шлюз недоступен","Gateway unavailable. Retrying locally.":"Шлюз недоступен. Повторяем локальное подключение.","Connecting...":"Подключение…","Disconnected locally.":"Локальное подключение завершено.","Connect":"Подключить","Disconnect":"Отключить","Pause":"Пауза","Resume":"Продолжить","Paused":"Приостановлено","Take control":"Взять управление","Release control":"Освободить управление","Controlling":"Управление активно","Requesting control":"Запрос управления","Observer":"Просмотр","Available":"Доступно","Unavailable":"Недоступно","Power unavailable":"Питание недоступно","Reload Exoboot":"Перезагрузить Exoboot","Restart console":"Перезапустить консоль","Power off":"Выключить","Status":"Состояние","Screen":"Экран","Input":"Ввод","Power":"Питание","Update":"Обновление","Local USB observer.":"Локальный USB-просмотр.","Local USB observer - WebSocket":"Локальный USB-просмотр · WebSocket","Demonstration data - WebSocket":"Демонстрационные данные · WebSocket","Demonstration data — no physical console.":"Демонстрационные данные — без физической консоли.","Waiting for gateway":"Ожидание шлюза","Not established":"Не установлен","Session established":"Сеанс установлен","Synthetic source":"Демонстрационный источник","Access denied by the local gateway.":"Локальный шлюз отказал в доступе.","Another controller owns the session":"Сеанс занят другим клиентом","Waiting for device telemetry":"Ожидание телеметрии","Telemetry unavailable or expired":"Телеметрия недоступна или устарела","Telemetry unavailable":"Телеметрия недоступна","No current sample":"Нет актуального значения","valid":"Актуально","stale":"Устарело","failed":"Ошибка измерения","unobserved":"Нет наблюдений"};
  const c=key=>copy[key]?.[language==="ru"?1:0]||key;
  Object.assign(messages,{
    "DEMO / synthetic":"ДЕМО / синтетические данные","DESKTOP SESSION":"СЕАНС ПРИЛОЖЕНИЯ","HEADLESS SERVICE":"ФОНОВАЯ СЛУЖБА",
    "Accepted by gateway; device completion not verified.":"Принято шлюзом; выполнение на устройстве ещё не подтверждено.",
    "Another controller owns the session. Not sent.":"Сеанс занят другим клиентом. Команда не отправлена.",
    "Power request rejected. Not sent.":"Запрос питания отклонён. Команда не отправлена.",
    "Request cancelled before transmission.":"Запрос отменён до отправки.",
    "Request expired or session changed; not sent.":"Запрос истёк или сеанс изменился. Команда не отправлена.",
    "Request outcome unknown. No automatic retry.":"Результат запроса неизвестен. Автоматического повтора нет.",
    "Session changed; waiting for current frame":"Сеанс изменился; ожидается актуальный кадр",
    "Waiting for new session":"Ожидание нового сеанса","Waiting to submit confirmed request.":"Ожидание отправки подтверждённого запроса.",
    "WebSocket unavailable; using HTTP.":"WebSocket недоступен; используется HTTP.","Stream unavailable":"Поток недоступен",
    "Snapshot unavailable":"Кадр недоступен","Status unavailable":"Состояние недоступно","Unsupported status":"Неподдерживаемое состояние",
    "Invalid image":"Некорректное изображение","Invalid image size":"Некорректный размер изображения",
    "New device session or schema":"Новый сеанс или формат телеметрии","Disconnected":"Отключено"
  });
  function t(text){
    if(language!=="ru")return text;
    if(messages[text])return messages[text];
    if(/^(Paused · )?Displayed frame \d+( · stale source)?$/.test(text))return text.replace("Paused · ","Пауза · ").replace("Displayed frame ","Отображается кадр ").replace(" · stale source"," · устаревший источник");
    if(/^Device telemetry · cached \d+ s ago$/.test(text))return text.replace("Device telemetry · cached ","Телеметрия устройства · кэш ").replace(" s ago"," с назад");
    return text;
  }
  window.ExobootText={t,get language(){return language;}};
  const label=item=>language==="ru"?item.ru:item.name;
  const description=item=>language==="ru"?(item.ruDescription||item.description):item.description;
  function icon(name,className=""){
    const svg=document.createElementNS("http://www.w3.org/2000/svg","svg"),use=document.createElementNS("http://www.w3.org/2000/svg","use");
    svg.setAttribute("aria-hidden","true");if(className)svg.setAttribute("class",className);use.setAttribute("href","#exo-icon-"+name);svg.append(use);return svg;
  }
  function navEvent(){window.dispatchEvent(new Event("exoboot:contextchange"));}
  function saveView(){memory.set(current.id,{item:selected?.id??null,middle:$("route-list").scrollTop});detailScroll.set(selected?.route||current.route,$("inspector").scrollTop);}
  function setHash(route){window.history.replaceState(null,"","#"+route);}
  function show(row,activate=false,remember=true){
    if(remember)saveView();selected=row;navEvent();
    const pane=row?.webView||"home";
    for(const node of $$("[data-pane]"))node.hidden=!node.dataset.pane.split(" ").includes(pane);
    for(const node of $$(".route-row"))node.dataset.selected=String(node.dataset.route===row?.id);
    $("inspector-path").textContent=(row?.route||current.route).replaceAll("/"," / ").toUpperCase();
    $("inspector-title").textContent=row?label(row):(language==="ru"?"Консоль — в центре внимания.":"Your console, in focus.");
    $("inspector-description").textContent=row?(row.details?.[language]||description(row)):(language==="ru"?"Текущий сеанс, его возможности и полезные сведения в одном месте.":"The current session, its capabilities and useful details in one place.");
    $("unavailable-reason").textContent=language==="ru"?"Штатный Web/MEAPI-контракт этой сборки не предоставляет эту операцию. KVM остаётся доступен по возможностям текущего сеанса.":"This build's existing Web/MEAPI contract does not expose this operation. KVM remains available according to the current session capabilities.";
    if(activate){$("shell").dataset.mobileDetail="true";$("inspector").focus({preventScroll:true});}
    $("inspector").scrollTop=detailScroll.get(row?.route||current.route)||0;
    setHash(row?.route||current.route);saveView();
  }
  function root(root,activate=false){
    saveView();
    current=root;const remembered=memory.get(root.id);
    for(const [id,button] of rootButtons){if(id===root.id)button.setAttribute("aria-current","page");else button.removeAttribute("aria-current");}
    $("hierarchy-title").textContent=label(root);$("status-context").textContent=label(root);$("route-list").replaceChildren();
    for(const row of root.children){
      const button=document.createElement("button"),body=document.createElement("span"),title=document.createElement("strong"),sub=document.createElement("small");
      button.type="button";button.className="route-row";button.dataset.route=row.id;title.textContent=label(row);sub.textContent=description(row);body.append(title,sub);button.append(icon(row.icon),body,icon("chevron-right","row-arrow"));
      button.addEventListener("focus",()=>{if(selected!==row)show(row)});
      button.addEventListener("pointerenter",e=>{if(e.pointerType==="mouse"&&selected!==row)show(row)});
      button.addEventListener("click",()=>show(row,true));$("route-list").append(button);
    }
    if(!root.children.length){
      const b=document.createElement("button");b.className="route-row";b.type="button";b.append(icon("home"));const span=document.createElement("span");span.textContent=language==="ru"?"Обзор устройства":"Device overview";b.append(span,icon("chevron-right","row-arrow"));b.addEventListener("click",()=>show(null,true));$("route-list").append(b);
      for(const [a,b] of [["IPMI","USB"],["MEAPI","v1"],[c("access"),language==="ru"?"По возможностям":"Capability-based"]]){const item=document.createElement("div"),key=document.createElement("span"),val=document.createElement("strong");item.className="home-list-row";key.textContent=a;val.textContent=b;item.append(key,val);$("route-list").append(item);}
    }
    selected=null;show(root.children.find(r=>r.id===remembered?.item)||root.children[0]||null,false,false);
    $("route-list").scrollTop=remembered?.middle||0;
    $("shell").dataset.mobileDetail=String(activate||!root.children.length);
  }
  function openRoute(id){for(const r of model.roots){const row=r.children.find(x=>x.id===id);if(row){if(current!==r)root(r);show(row,true);return;}}}
  function buildRoots(){
    $("root-rail").replaceChildren();rootButtons.clear();
    for(const r of model.roots){const b=document.createElement("button"),s=document.createElement("span");b.type="button";b.className="root-tab";b.dataset.root=r.id;s.textContent=label(r);b.append(icon(r.icon),s);b.addEventListener("focus",()=>{if(current!==r)root(r)});b.addEventListener("pointerenter",e=>{if(e.pointerType==="mouse"&&current!==r)root(r)});b.addEventListener("click",()=>root(r));$("root-rail").append(b);rootButtons.set(r.id,b);}
  }
  function back(){
    if(!$("shade-layer").hidden){closeShade();return;}
    if($("confirm-dialog").open){finishConfirm(false);return;}
    if(window.matchMedia("(max-width:600px)").matches&&$("shell").dataset.mobileDetail==="true"&&current.children.length){$("shell").dataset.mobileDetail="false";([...$("route-list").querySelectorAll("button")].find(b=>b.dataset.route===selected?.id)||$("route-list").querySelector("button"))?.focus();return;}
    rootButtons.get(current.id)?.focus();
  }
  function shadeTab(id){
    for(const b of $$("[data-shade]")){if(b.dataset.shade===id)b.setAttribute("aria-current","page");else b.removeAttribute("aria-current");}
    const target=$("shade-detail");target.replaceChildren();
    const info=document.createElement("span");
    const values={system:["Device observations from the existing cache.","Сведения из существующего кэша устройства."],modules:["Module providers are not exposed by this gateway. IRIS, ASMODEUS, Memory Fabric, Skrillex and Exodus remain owned by their runtimes.","Этот шлюз не публикует модули. IRIS, ASMODEUS, Memory Fabric, Skrillex и Exodus остаются в ведении своих сред исполнения."],connections:["One authenticated USB owner; this browser observes its session.","Один авторизованный владелец USB; браузер отображает его сеанс."],settings:["Local interface settings; no owner configuration is changed.","Локальные настройки интерфейса; конфигурация владельца не меняется."]};
    info.textContent=values[id][language==="ru"?1:0];target.append(info);
    if(id!=="modules"){const b=document.createElement("button");b.className="secondary";b.textContent=id==="settings"?c("settings"):id==="system"?c("viewTelemetry"):c("openRemote");b.addEventListener("click",()=>{closeShade();openRoute(id==="settings"?"EXO_PAGE_SETUP":id==="system"?"EXO_PAGE_DIAGNOSTICS":"EXO_PAGE_MANAGEMENT")});target.append(b);}
  }
  function openShade(){
    if(!$("shade-layer").hidden)return;
    shadeReturn=document.activeElement;navEvent();$("shade-layer").hidden=false;$("shell").inert=true;$("shade-open").setAttribute("aria-expanded","true");shadeTab("system");$("shade-close").focus();
  }
  function closeShade(){
    $("shade-layer").hidden=true;$("shell").inert=false;$("shade-open").setAttribute("aria-expanded","false");const focus=shadeReturn;shadeReturn=null;if(focus?.isConnected)focus.focus({preventScroll:true});
  }
  function finishConfirm(accept){if(!confirmResolve)return;const done=confirmResolve;confirmResolve=null;$("confirm-dialog").close();done(accept);}
  window.ExobootUI={confirmPower(action){
    if(confirmResolve)return Promise.resolve(false);navEvent();$("confirm-title").textContent=t(action);$("confirm-dialog").showModal();$("confirm-cancel").focus();return new Promise(resolve=>{confirmResolve=resolve;});
  }};
  $("confirm-cancel").addEventListener("click",()=>finishConfirm(false));$("confirm-accept").addEventListener("click",()=>finishConfirm(true));$("confirm-dialog").addEventListener("cancel",e=>{e.preventDefault();finishConfirm(false)});
  $("nav-back").addEventListener("click",back);$("shade-open").addEventListener("click",openShade);$("shade-close").addEventListener("click",closeShade);$("shade-backdrop").addEventListener("click",closeShade);
  for(const b of $$("[data-shade]")){b.addEventListener("click",()=>shadeTab(b.dataset.shade));b.addEventListener("focus",()=>shadeTab(b.dataset.shade));}
  for(const b of $$("[data-open-route]"))b.addEventListener("click",()=>openRoute(b.dataset.openRoute));
  function translate(){document.documentElement.lang=language;for(const node of $$("[data-copy]"))node.textContent=c(node.dataset.copy);buildRoots();root(current);}
  $("language").addEventListener("change",()=>{language=$("language").value==="ru"?"ru":"en";translate();window.dispatchEvent(new Event("exoboot:languagechange"));});
  $("appearance").addEventListener("change",()=>{document.documentElement.dataset.theme=$("appearance").value==="daylight"?"daylight":"obsidian";window.dispatchEvent(new Event("exoboot:localthemechange"));window.dispatchEvent(new Event("exoboot:themechange"));});
  window.addEventListener("exoboot:status",e=>{
    const s=e.detail;$("home-connection").textContent=t(s?.connected?"Connected":"Waiting for gateway");$("home-source").textContent=s?.source||"—";$("home-access").textContent=t(!s?.connected?"Not established":s.source==="demo"?"Synthetic source":"Session established");$("shade-session").textContent=t(s?.connected?"Connected":"Waiting for connection");$("security-auth").textContent=$("home-access").textContent;
  });
  function focusables(container){return [...container.querySelectorAll('button:not(:disabled),select:not(:disabled),input:not(:disabled),summary,[tabindex="0"]')].filter(n=>n.getClientRects().length);}
  function trap(event,container){if(event.key!=="Tab")return;const nodes=focusables(container),i=nodes.indexOf(document.activeElement);if(!nodes.length)return;if(event.shiftKey&&i<=0){event.preventDefault();nodes.at(-1).focus()}else if(!event.shiftKey&&i===nodes.length-1){event.preventDefault();nodes[0].focus()}}
  function navigate(key){
    const focus=document.activeElement;
    const overlay=$("confirm-dialog").open?$("confirm-dialog"):!$("shade-layer").hidden?$("zephyr-shade"):null;
    if(overlay){
      if(key==="Escape"){back();return true;}
      if(["ArrowUp","ArrowDown","ArrowLeft","ArrowRight"].includes(key)){
        const nodes=focusables(overlay),i=nodes.indexOf(focus),direction=key==="ArrowUp"||key==="ArrowLeft"?-1:1;
        nodes[Math.max(0,Math.min(nodes.length-1,i+direction))]?.focus();return true;
      }
      return false;
    }
    if(focus?.matches("input,select,textarea")||focus===$("frame"))return false;
    if(key==="Escape"){back();return true;}
    const roots=[...rootButtons.values()],rows=[...$("route-list").querySelectorAll("button")];
    const rememberedRow=rows.find(b=>b.dataset.route===selected?.id)||rows[0];
    if(key==="F6"){if(roots.includes(focus)){rememberedRow?.focus();}else if(rows.includes(focus)){$("inspector").focus();}else{rootButtons.get(current.id).focus();}return true;}
    if(roots.includes(focus)){
      if(key==="ArrowDown"||key==="ArrowUp"){roots[Math.max(0,Math.min(4,roots.indexOf(focus)+(key==="ArrowDown"?1:-1)))].focus();return true;}
      if(key==="ArrowRight"){rememberedRow?.focus();return true;}
    }else if(rows.includes(focus)){
      if(key==="ArrowDown"||key==="ArrowUp"){const next=rows[Math.max(0,Math.min(rows.length-1,rows.indexOf(focus)+(key==="ArrowDown"?1:-1)))];next.focus();next.scrollIntoView({block:"nearest"});return true;}
      if(key==="ArrowLeft"){rootButtons.get(current.id).focus();return true;}
      if(key==="ArrowRight"){show(selected,true);return true;}
    }else if(focus===$("inspector")||$("inspector").contains(focus)){
      if(key==="ArrowDown"||key==="ArrowUp"){
        const nodes=focusables($("inspector")),i=nodes.indexOf(focus);
        nodes[Math.max(0,Math.min(nodes.length-1,i+(key==="ArrowDown"?1:-1)))]?.focus();return true;
      }
      if(key==="ArrowLeft"){rows.find(b=>b.dataset.route===selected?.id)?.focus();return true;}
    }
    return false;
  }
  document.addEventListener("keydown",e=>{if(!$("shade-layer").hidden)trap(e,$("zephyr-shade"));if(navigate(e.key))e.preventDefault();});
  // Standard-mapped gamepads only; semantic navigation never injects KVM input.
  // A/B are rising-edge only. D-pad repeats after 350ms, then every 140ms.
  let buttons=[],held=null,nextRepeat=0,gamepadTimer=null,padIdentity=null,padArmed=false;
  function disarmPad(){buttons=[];held=null;padArmed=false;}
  window.addEventListener("blur",disarmPad);
  window.addEventListener("gamepadconnected",disarmPad);
  window.addEventListener("gamepaddisconnected",disarmPad);
  document.addEventListener("focusin",event=>{if(event.target===$("frame"))disarmPad();});
  document.addEventListener("visibilitychange",()=>{if(document.hidden)disarmPad();});
  function pollPad(){
    const gp=[...(navigator.getGamepads?.()||[])].find(p=>p?.mapping==="standard");
    const identity=gp?gp.index+":"+gp.id:null;
    if(identity!==padIdentity){padIdentity=identity;disarmPad();}
    if(gp && document.hasFocus() && !document.hidden && document.activeElement!==$("frame")){
      const now=performance.now(),pressed=n=>gp.buttons[n]?.pressed===true;
      const direction=pressed(12)?"ArrowUp":pressed(13)?"ArrowDown":pressed(14)?"ArrowLeft":pressed(15)?"ArrowRight":null;
      // A held button crossing window/KVM/gamepad ownership is not a new
      // activation. Require neutral before accepting any navigation edge.
      if(!padArmed){if(!pressed(0)&&!pressed(1)&&!direction)padArmed=true;}
      else{
        if(direction!==held){held=direction;nextRepeat=now+350;if(direction)navigate(direction);}else if(direction&&now>=nextRepeat){navigate(direction);nextRepeat=now+140;}
        if(pressed(0)&&!buttons[0]&&document.activeElement?.matches("button:not(:disabled)"))document.activeElement.click();
        if(pressed(1)&&!buttons[1])back();
      }
      buttons=gp.buttons.map(b=>b.pressed);
    }else disarmPad();
    gamepadTimer=setTimeout(pollPad,50);
  }
  window.addEventListener("pagehide",()=>{clearTimeout(gamepadTimer);disarmPad();finishConfirm(false);});
  window.addEventListener("pageshow",e=>{if(e.persisted)pollPad();});
  const initialHash=window.location.hash.slice(1);translate();
  const initialRoot=model.roots.find(r=>r.route===initialHash||r.children.some(c=>c.route===initialHash));
  if(initialRoot){root(initialRoot);const row=initialRoot.children.find(r=>r.route===initialHash);if(row)show(row,true);}
  window.addEventListener("hashchange",()=>{const hash=window.location.hash.slice(1);const owner=model.roots.find(r=>r.route===hash||r.children.some(c=>c.route===hash));if(owner){root(owner);const row=owner.children.find(r=>r.route===hash);if(row)show(row,true);}});
  pollPad();
})();
