"""Boot original PEG C++ on ExQlem and retain real LCD evidence."""
import argparse
import json
from pathlib import Path
import socket
import subprocess
import tempfile
import time

W, H = 320, 528

def test(qemu, elf, out, direct=False, action_strip=False):
    out.mkdir(parents=True, exist_ok=True)
    serial = out / "serial.txt"
    serial.write_bytes(b"")
    with tempfile.TemporaryDirectory() as tmp:
        path = str(Path(tmp) / "qmp")
        machine = "classpad,vram=0x0c000000" if direct else "classpad"
        proc = subprocess.Popen([qemu, "-M", machine, "-kernel", str(elf),
                                 "-display", "none", "-monitor", "none",
                                 "-serial", "file:" + str(serial),
                                 "-qmp", f"unix:{path},server=on,wait=off"],
                                stdout=subprocess.DEVNULL)
        try:
            until = time.monotonic() + 20
            while not Path(path).exists():
                if time.monotonic() > until or proc.poll() is not None:
                    raise RuntimeError("QMP unavailable")
                time.sleep(.025)
            with socket.socket(socket.AF_UNIX) as sock:
                sock.settimeout(15)
                sock.connect(path)
                f = sock.makefile("rwb")
                f.readline()
                def call(name, args=None):
                    f.write((json.dumps({"execute": name, "arguments": args or {}})+"\n").encode())
                    f.flush()
                    while True:
                        raw = f.readline()
                        if not raw:
                            raise RuntimeError("QMP closed")
                        msg = json.loads(raw)
                        if "error" in msg:
                            raise RuntimeError(msg["error"])
                        if "return" in msg:
                            return msg["return"]
                call("qmp_capabilities")
                def wait_log(fragment, count=1):
                    end=time.monotonic()+15
                    while time.monotonic()<end:
                        log=serial.read_text(errors="replace")
                        if "FAIL" in log or "!" in log or proc.poll() is not None:
                            raise RuntimeError(log)
                        if log.count(fragment)>=count:
                            return
                        time.sleep(.02)
                    raise RuntimeError(f"missing {fragment!r}: {log}")
                def screenshot(name):
                    frame=out/(name+".ppm")
                    call("stop")
                    call("screendump", {"filename": str(frame.resolve())})
                    call("cont")
                    head,pixels=frame.read_bytes().split(b"255\n",1)
                    assert head.split()==[b"P6",b"320",b"528"] and len(pixels)==W*H*3
                    assert len(set(zip(pixels[::3], pixels[1::3], pixels[2::3]))) >= 4, "blank or incomplete desktop"
                    print(machine, name, "PASS", flush=True)
                    return pixels
                def pen(x,y,down,button=True):
                    ev=[{"type":"abs","data":{"axis":"x","value":(x*32768+W-1)//W}},
                        {"type":"abs","data":{"axis":"y","value":(y*32768+H-1)//H}}]
                    if button:
                        ev.append({"type":"btn","data":{"button":"left","down":down}})
                    call("input-send-event",{"events":ev})
                try:
                    wait_log("PEG C++ ready")
                    wait_log("MMENU mailbox 5")
                    wait_log("PEG task snapshot ready")
                    wait_log("6 standby")
                    wait_log("PEG tasks changed")
                except RuntimeError:
                    call("stop")
                    print(call("human-monitor-command", {"command-line": "info registers"}))
                    call("screendump", {"filename": str((out / "failed.ppm").resolve())})
                    raise
                def region(frame, x, y, w, h):
                    return b"".join(frame[(row*W+x)*3:(row*W+x+w)*3]
                                    for row in range(y,y+h))
                raw = Path("build/pegcpp/wallpaper.rgb565").read_bytes()
                assert len(raw) == W * H * 2
                expected = bytearray()
                for i in range(0, len(raw), 2):
                    value = raw[i] << 8 | raw[i+1]
                    r, g, b = value >> 11, (value >> 5) & 63, value & 31
                    expected.extend((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2))
                wait_log("PEG setup language")
                language = screenshot("00a-language")

                def rgb565(value):
                    r, g, b = value >> 11, (value >> 5) & 63, value & 31
                    return bytes((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2))

                def verify_popup(frame, bottom, left=10, right=308):
                    # Independent translation of FUN_800fef34; exact corner
                    # intersections and bottom scanlines from the ROM palette.
                    sides = (0x5acb, 0xbdd7, 0xdedb, 0xef5d, 0xf79e)
                    for dy, (inset, color) in enumerate(zip(
                            (1, 1, 2, 3, 4),
                            (0xbdd7, 0xad55, 0xce59, 0xe71c, 0xf79e))):
                        for dx in range(8):
                            expected_color = color if dx >= inset else sides[dx]
                            for x in (left + dx, right - dx):
                                assert region(frame, x, 31 + dy, 1, 1) == rgb565(expected_color), (
                                    "popup top corner", x, 31 + dy)
                    for dy, color in enumerate(
                            (0xb596, 0x5acb, 0x9492, 0xa514, 0xbdd7, 0xdedb, 0xf79e)):
                        assert region(frame, 160, bottom - 6 + dy, 1, 1) == rgb565(color), (
                            "popup bottom edge", bottom - 6 + dy)

                def verify_text(frame, x, y, w, h):
                    sample = region(frame, x, y, w, h)
                    colors = set(zip(sample[::3], sample[1::3], sample[2::3]))
                    assert tuple(rgb565(0x5acb)) in colors, "CPPEG text foreground missing"
                    assert tuple(rgb565(0xe71c)) in colors, "CPPEG text shadow missing"
                    assert (0, 0, 0) not in colors, "unexpected black text"

                verify_popup(language, 358)
                verify_text(language, 20, 55, 230, 25)
                verify_text(language, 75, 120, 160, 23)
                verify_text(language, 45, 319, 50, 20)
                def event_count(event):
                    return serial.read_text(errors="replace").count(event)

                def down_at(x, y, button=True):
                    n = event_count("8 pen down")
                    pen(x, y, True, button)
                    wait_log("8 pen down", n + 1)

                def up_at(x, y):
                    n = event_count("8 pen up")
                    pen(x, y, False)
                    wait_log("8 pen up", n + 1)
                    time.sleep(.035)

                def tap(x, y):
                    down_at(x, y)
                    up_at(x, y)

                def strip_action(action):
                    # The stock emulator lacks off-LCD touch generation. The
                    # feature build uses the same guest input path as hardware.
                    if action_strip:
                        key = {"resize": "f4", "swap": "f5", "settings": "f1"}[action]
                        marker = "PEG actbar " + action
                        n = event_count(marker)
                        call("send-key", {"keys":[{"type":"qcode","data":key}], "hold-time":100})
                        wait_log(marker, n + 1)
                    else:
                        tap(18, 14)
                        if action != "settings":
                            tap(42, {"resize":108, "swap":130}[action])
                    time.sleep(.05)

                def close_app():
                    n = event_count("PEG system close")
                    tap(306, 13)
                    wait_log("PEG system close", n + 1)

                tap(65, 132)
                language_selected = screenshot("00b-language-selected")
                assert region(language, 45, 116, 24, 68) != region(language_selected, 45, 116, 24, 68)
                tap(65, 330)
                wait_log("PEG setup keyboard")
                keyboard = screenshot("00c-keyboard")
                verify_popup(keyboard, 258)
                tap(65, 135)
                screenshot("00d-keyboard-selected")
                tap(65, 230)
                wait_log("PEG setup battery")
                battery = screenshot("00e-battery")
                verify_popup(battery, 258)
                tap(65, 178)
                screenshot("00f-battery-selected")
                tap(160, 230)
                wait_log("PEG setup confirmation")
                warning = screenshot("00g-battery-confirmation")
                verify_popup(warning, 358)
                assert len(set(region(warning, 27, 45, 70, 65))) > 20, "warning bitmap missing"
                tap(65, 330)
                wait_log("PEG first boot complete Ni-MH")
                desktop = screenshot("01-desktop")
                assert region(desktop,0,0,W,54) == region(expected,0,0,W,54), "wallpaper header mismatch"
                # CPPEG RGB565 title fill and interactive View menu.
                assert region(desktop,240,80,1,1) == bytes((107,105,107)), "CPPEG title palette missing"
                down_at(38, 104)
                up_at(38, 104)
                menu = screenshot("01a-menu")
                assert region(menu,18,114,80,26) != region(desktop,18,114,80,26), "menu did not open"
                down_at(42, 125)
                up_at(42, 125)
                wait_log("PEG menu refresh")
                screenshot("01b-menu-closed")
                down_at(38, 104)
                up_at(38, 104)
                down_at(42, 148)
                up_at(42, 148)
                wait_log("PEG full screen")
                fullscreen = screenshot("01c-fullscreen")
                assert region(fullscreen,3,69,314,420) != region(desktop,3,69,314,420)
                down_at(30, 115)
                up_at(30, 115)
                down_at(42, 159)
                up_at(42, 159)
                wait_log("PEG restored screen")
                screenshot("01d-restored")
                tap(38, 104)
                tap(55, 169)
                wait_log("PEG communication open")
                comm = screenshot("01e-communication")
                palette = (0x4a8b, 0x4acb, 0x5b0d, 0x638f, 0x7c52, 0x8cd4, 0x9536, 0x9d77)
                for dy, color in enumerate(palette):
                    assert region(comm, 200, 28 + dy, 1, 1) == rgb565(color)
                assert region(comm, 200, 45, 1, 1) == rgb565(0x9db8)
                for dy, color in enumerate((0xa5b8, 0xadf9, 0xbe39, 0xce9b)):
                    assert region(comm, 200, 60 + dy, 1, 1) == rgb565(color)
                assert region(comm, 0, 0, W, 54) != region(desktop, 0, 0, W, 54)
                tap(100, 14)
                screenshot("01f-communication-menu")
                tap(112, 39)
                wait_log("PEG communication setup")
                setup = screenshot("01g-communication-setup")
                verify_popup(setup, 383, 3, 316)
                tap(275, 72)
                screenshot("01h-cable-choices")
                tap(65, 98)
                tap(275, 122)
                screenshot("01i-speed-choices")
                tap(65, 162)
                tap(65, 355)
                wait_log("PEG communication settings applied")
                configured = screenshot("01j-communication-3pin")
                assert region(configured, 4, 74, 306, 80) != region(comm, 4, 74, 306, 80)
                tap(20, 45)
                wait_log("PEG communication transmit")
                screenshot("01k-communication-transmit")
                tap(245, 230)
                tap(65, 45)
                wait_log("PEG communication receive")
                screenshot("01l-communication-receive")
                tap(245, 230)
                tap(10, 14)
                tap(30, 39)
                wait_log("PEG communication closed")
                screenshot("01m-communication-closed")
                tap(38, 104)
                tap(55, 191)
                wait_log("PEG program editor open")
                loader = screenshot("01n-program-loader")
                tap(290, 90)
                folders = screenshot("01o-program-folders")
                assert region(folders, 250, 92, 1, 1) == rgb565(0xffff), "combo prompt must remain white"
                assert region(folders, 290, 90, 1, 1) != region(loader, 290, 90, 1, 1), "open arrow not selected"
                tap(125, 145)
                wait_log("PEG program selection")
                tap(290, 128)
                screenshot("01p-program-names")
                tap(125, 156)
                wait_log("PEG program selection", 2)
                tap(20, 45)
                wait_log("PEG program source open")
                source = screenshot("01q-program-source")
                call("send-key", {"keys":[{"type":"qcode","data":"ctrl"}], "hold-time":100})
                wait_log("8 key up 00b3")
                wait_log("PEG keyboard shown")
                keypad = screenshot("01r-program-keyboard")
                assert region(source, 2, 285, 316, 210) != region(keypad, 2, 285, 316, 210)
                tap(18, 365)
                wait_log("PEG editor input q")
                tap(18, 433)
                tap(18, 365)
                wait_log("PEG editor input Q")
                tap(290, 477)
                wait_log("PEG editor input ~")
                screenshot("01s-program-typed")
                call("send-key", {"keys":[{"type":"qcode","data":"ctrl"}], "hold-time":100})
                wait_log("8 key up 00b3", 2)
                wait_log("PEG keyboard hidden")
                tap(145, 45)
                wait_log("PEG program saved")
                tap(20, 45)
                wait_log("PEG program loader shown")
                tap(60, 45)
                wait_log("PEG program new dialog")
                screenshot("01t-program-new")
                call("send-key", {"keys":[{"type":"qcode","data":"ctrl"}], "hold-time":100})
                wait_log("8 key up 00b3", 3)
                wait_log("PEG keyboard shown", 2)
                tap(18, 365)
                wait_log("PEG editor input q", 2)
                tap(65, 230)
                wait_log("PEG program created")
                screenshot("01u-program-created")
                tap(20, 45)
                wait_log("PEG program loader shown", 2)
                tap(290, 128)
                screenshot("01v-program-list-after-create")
                tap(10, 250)
                tap(140, 45)
                wait_log("PEG program output opened")
                screenshot("01va-program-output-split")
                strip_action("swap")
                wait_log("PEG split swapped")
                screenshot("01vb-program-output-swap")
                strip_action("resize")
                wait_log("PEG split expanded")
                screenshot("01vc-program-output-expanded")
                strip_action("resize")
                wait_log("PEG split restored")
                screenshot("01vd-program-output-restored")
                close_app()
                screenshot("01w-program-closed")
                tap(85, 104)
                tap(105, 169)
                wait_log("PEG keyboard dialog open")
                dialog = screenshot("01x-keyboard-dialog")
                call("send-key", {"keys":[{"type":"qcode","data":"ctrl"}], "hold-time":100})
                wait_log("8 key up 00b3", 4)
                wait_log("PEG keyboard shown", 3)
                screenshot("01y-keyboard-dialog-open")
                tap(18, 365)
                wait_log("PEG editor input q", 3)
                tap(46, 365)
                wait_log("PEG editor input w")
                typed = screenshot("01z-keyboard-dialog-typed")
                assert region(dialog, 20, 86, 275, 64) != region(typed, 20, 86, 275, 64)
                down_at(23, 100)
                down_at(90, 100, False)
                up_at(90, 100)
                wait_log("PEG clipboard selection")
                marked = screenshot("01z1-clipboard-selected")
                tap(60, 177)
                wait_log("PEG clipboard copy")
                tap(150, 177)
                wait_log("PEG clipboard cut")
                cut = screenshot("01z2-clipboard-cut")
                assert region(marked,20,86,275,64) != region(cut,20,86,275,64)
                tap(245, 177)
                wait_log("PEG clipboard paste")
                pasted = screenshot("01z3-clipboard-paste")
                assert region(cut,20,86,275,64) != region(pasted,20,86,275,64)
                tap(65, 230)
                wait_log("PEG keyboard dialog accepted")
                screenshot("01za-keyboard-dialog-result")
                close_app()
                tap(85, 104)
                tap(105, 125)
                wait_log("PEG task manager opened")
                split = screenshot("01zb-task-manager")
                tap(306, 269)
                wait_log("PEG scroll changed")
                scrolled = screenshot("01zc-task-scroll")
                assert region(split, 8, 113, 280, 155) != region(scrolled, 8, 113, 280, 155)
                # Stock 25px arrows and rounded, plain grey thumb.
                assert region(scrolled, 295, 270, 1, 1) == rgb565(0xad55)
                tap(305, 227)
                wait_log("PEG scroll changed", 2)
                screenshot("01zca-task-page-scroll")
                # The thumb starts near y=157 after paging; move it farther down.
                down_at(304, 171)
                down_at(304, 211, False)
                up_at(304, 211)
                wait_log("PEG scroll changed", 3)
                screenshot("01zcb-task-thumb-scroll")
                strip_action("swap")
                wait_log("PEG split swapped", 2)
                swapped = screenshot("01zd-task-swapped")
                assert region(split, 3, 69, 314, 22) != region(swapped, 3, 69, 314, 22)
                strip_action("resize")
                wait_log("PEG split expanded", 2)
                screenshot("01ze-task-expanded")
                strip_action("swap")
                wait_log("PEG split swapped", 3)
                screenshot("01zf-task-expanded-other")
                strip_action("resize")
                wait_log("PEG split restored", 2)
                screenshot("01zg-task-restored")
                close_app()
                tap(85, 104)
                tap(105, 147)
                wait_log("PEG spreadsheet opened")
                screenshot("01zh-spreadsheet")
                tap(120, 132)
                wait_log("PEG spreadsheet cell selected")
                call("send-key", {"keys":[{"type":"qcode","data":"ctrl"}], "hold-time":100})
                wait_log("8 key up 00b3", 5)
                wait_log("PEG keyboard shown", 4)
                tap(18, 332)
                wait_log("PEG editor input 1")
                tap(60, 14)
                tap(68, 83)
                wait_log("PEG spreadsheet cell saved", 2)
                screenshot("01zi-spreadsheet-keyboard")
                call("send-key", {"keys":[{"type":"qcode","data":"ctrl"}], "hold-time":100})
                wait_log("8 key up 00b3", 6)
                wait_log("PEG keyboard hidden", 4)
                tap(306, 460)
                screenshot("01zj-spreadsheet-scroll")
                tap(279, 483)
                screenshot("01zja-spreadsheet-hscroll")
                tap(14, 483)
                tap(306, 131)
                tap(52, 133)
                wait_log("PEG spreadsheet cell selected", 2)
                tap(225, 45)
                wait_log("PEG spreadsheet plot opened")
                screenshot("01zjb-spreadsheet-plot")
                strip_action("swap")
                wait_log("PEG split swapped", 4)
                screenshot("01zjc-spreadsheet-plot-swapped")
                strip_action("resize")
                wait_log("PEG split expanded", 3)
                screenshot("01zjd-spreadsheet-expanded")
                strip_action("resize")
                wait_log("PEG split restored", 3)
                screenshot("01zje-spreadsheet-restored")
                close_app()
                screenshot("01zk-apps-closed")
                tap(85, 104)
                tap(105, 191)
                wait_log("PEG settings opened")
                storage = screenshot("01zl-settings-storage")

                def verify_notebook(frame, selected):
                    # FW 7002 VFT_Class_0192::virtual_248 / DrawTabs:
                    # StockFont3 has height 16, longest label width 91, X pad 8.
                    # FullAppRectangle starts at (3, 69). The unused tail is
                    # intentional; the selected tab opens only its own seam.
                    left, top, width, height = 3, 69, 99, 24
                    for i in range(3):
                        x = left + i * width
                        assert region(frame, x + 5, top, 1, 1) == rgb565(0x8410)
                        seam = 0xffff if i == selected else 0x8410
                        assert region(frame, x + 20, top + height, 1, 1) == rgb565(seam)
                    assert region(frame, 310, top + 12, 1, 1) == rgb565(0xffff)
                    assert region(frame, 310, top + height, 1, 1) == rgb565(0x8410)

                verify_notebook(storage, 0)
                tap(155, 83)
                wait_log("PEG notebook tab changed")
                memory = screenshot("01zm-settings-memory")
                verify_notebook(memory, 1)
                assert region(storage,8,105,300,280) != region(memory,8,105,300,280)
                tap(255,83)
                wait_log("PEG notebook tab changed",2)
                verify_notebook(screenshot("01zn-settings-eactivity"), 2)
                tap(155,83)
                wait_log("PEG notebook tab changed",3)
                # Settings uses the original cog and a separate System menu.
                tap(60,14)
                menu = screenshot("01zo-settings-menu")
                # System begins at x=35 (cog width 22 + 10, starting at x=3).
                assert region(menu, 35, 27, 1, 1) == rgb565(0x8410)
                tap(90,208)
                wait_log("PEG settings dialog opened")
                screenshot("01zp-settings-language")
                tap(65,330)
                wait_log("PEG settings selection saved")
                verify_notebook(screenshot("01zr-notebook-corners"), 1)
                tap(60,14)
                tap(90,232)
                wait_log("PEG submenu opened")
                screenshot("01zra-settings-power-submenu")
                tap(280,256)
                wait_log("PEG settings dialog opened",2)
                screenshot("01zs-power-properties")
                tap(280,90)
                screenshot("01zt-power-choices")
                tap(165,141)
                tap(65,470)
                wait_log("PEG settings options saved")
                tap(60,14)
                tap(90,83)
                wait_log("PEG settings dialog opened",3)
                screenshot("01zu-ending-screen")
                tap(65,354)
                wait_log("PEG settings options saved",2)
                tap(60,14)
                tap(90,184)
                wait_log("PEG settings dialog opened",4)
                screenshot("01zv-hollyhock-launcher")
                tap(65,254)
                wait_log("PEG settings options saved",3)
                tap(60,14)
                tap(90,328)
                wait_log("PEG MCS browser opened")
                screenshot("01zw-mcs-browser")
                tap(30,44)
                screenshot("01zx-mcs-search-menu")
                tap(50,67)
                wait_log("PEG MCS browser search")
                tap(120,136)
                call("send-key", {"keys":[{"type":"qcode","data":"ctrl"}],"hold-time":100})
                wait_log("8 key up 00b3",7)
                screenshot("01zy-mcs-keyboard")
                tap(18,365)
                wait_log("PEG editor input q",4)
                tap(67,75)
                wait_log("PEG MCS browser search",2)
                filtered = screenshot("01zz-mcs-search-result")
                tap(145,75)
                tap(110,75)
                wait_log("PEG MCS browser next")
                reset = screenshot("01zza-mcs-browser-reset")
                assert region(filtered, 14, 172, 268, 58) != region(reset, 14, 172, 268, 58), "MCS filter did not change results"
                tap(22,75)
                wait_log("PEG MCS browser preview")
                screenshot("01zzb-mcs-browser-preview")
                tap(245,254)
                wait_log("PEG MCS browser closed")
                close_app()
                wait_log("PEG settings closed")
                screenshot("01zq-settings-closed")
                tap(85, 104)
                tap(105, 213)
                wait_log("PEG econ opened")
                screenshot("01zzc-econ-catalog")
                tap(100, 242)
                wait_log("PEG econ page opened")
                cost = screenshot("01zzd-econ-cost")

                def enter_number(x, y, digits):
                    tap(x, y)
                    for digit in digits:
                        call("send-key", {"keys":[{"type":"qcode","data":digit}],
                                          "hold-time":80})
                        time.sleep(.14)

                enter_number(150, 123, "100")
                enter_number(150, 153, "125")
                tap(50, 183)
                wait_log("PEG econ result 20\n")
                solved = screenshot("01zze-econ-margin")
                assert region(cost, 105, 171, 190, 26) != region(solved, 105, 171, 190, 26)
                tap(225, 45)
                wait_log("PEG econ options opened")
                screenshot("01zzf-econ-options")
                tap(65, 230)
                wait_log("PEG econ options closed")
                tap(20, 45)
                wait_log("PEG econ catalog")
                tap(100, 337)
                wait_log("PEG econ page opened", 2)
                screenshot("01zzg-econ-break-even")
                enter_number(150, 123, "20")
                enter_number(150, 153, "10")
                enter_number(150, 183, "100")
                enter_number(150, 213, "0")
                tap(50, 243)
                wait_log("PEG econ result 10\n")
                tap(50, 337)
                wait_log("PEG econ plot")
                graph = screenshot("01zzh-econ-plot")
                plot_pixels = region(graph, 13, 356, 294, 113)
                assert rgb565(0x001f) in plot_pixels and rgb565(0xf800) in plot_pixels
                close_app()
                tap(45, 440)
                released = event_count("8 key up 0031")
                call("send-key",{"keys":[{"type":"qcode","data":"1"}],"hold-time":100})
                wait_log("8 key up 0031", released + 1)
                edited = screenshot("02-edit")
                assert region(desktop,33,427,90,25) != region(edited,33,427,90,25), "edit field did not change"
                down_at(70, 70)
                down_at(84, 104, False)
                up_at(84, 104)
                dragged = screenshot("03-dragged")
                assert region(desktop,10,58,300,30) != region(dragged,10,58,300,30), "window did not move"
                assert region(dragged,12,60,8,28) == region(expected,12,60,8,28), "wallpaper not restored under moved window"
                assert region(dragged,40,478,32,29) != region(expected,40,478,32,29), "native icon missing"
                down_at(52, 490)
                up_at(52, 490)
                wait_log("PEG graphics drawn")
                graphics = screenshot("04-graphics")
                sample = region(graphics,30,165,245,220)
                colors = list(zip(sample[::3], sample[1::3], sample[2::3]))
                assert colors.count((0,190,0)) > 500, "original green polygon fill missing"
                assert colors.count((189,0,0)) > 500, "original red polygon fill missing"
                assert colors.count((0,0,0)) > 500, "original circle fill missing"
                down_at(208, 490)
                up_at(208, 490)
                wait_log("PEG timer red")
                red = screenshot("05-timer-red")
                assert region(red,100,220,1,1) == bytes((189,0,0)), "timer did not paint red"
                wait_log("PEG timer green")
                green = screenshot("06-timer-green")
                assert region(green,100,220,1,1) == bytes((0,190,0)), "timer did not paint green"
                call("quit")
        finally:
            if proc.poll() is None:
                proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("qemu")
    p.add_argument("elf",type=Path)
    p.add_argument("--out",type=Path,default=Path("build/pegcpp-test"))
    p.add_argument("--action-strip",action="store_true")
    args=p.parse_args()
    test(args.qemu,args.elf,args.out/"panel",action_strip=args.action_strip)
    test(args.qemu,args.elf,args.out/"vram",direct=True,action_strip=args.action_strip)
