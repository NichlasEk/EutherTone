"""Generate a bounded console for 522-character page arguments."""
import sys
from pathlib import Path

p = Path(sys.argv[1]) / 'comlib.c'
s = p.read_text()
a = s.index("unsigned char *com_readline()")
b = s.index('\nvoid com_print(', a)
s = s[:a] + '''static unsigned char cmd_buf[544] @ 0xc00;
unsigned char *com_readline()
{
    unsigned int pos = 0;
    unsigned char bad = 0;
    for (;;) {
        const unsigned char *in;
        unsigned char n, i;
        char reply[65];
        if (!usb_ready()) continue;
        n = usb_get_out_buffer(COM_ENDPOINT, &in);
        for (i = 0; i < n; ++i) reply[i] = in[i];
        reply[n] = 0;
        usb_arm_out_endpoint(COM_ENDPOINT);
        if (echo && n) send_string_sync(COM_ENDPOINT, reply);
        for (i = 0; i < n; ++i) {
            unsigned char ch = reply[i];
            if (ch == 10 || ch == 13) {
                if (bad || i + 1 != n) {
                    com_println("ERROR command");
                    pos = 0;
                }
                cmd_buf[pos] = 0;
                return cmd_buf;
            }
            if (pos >= sizeof(cmd_buf)-1 || ch < 32 || ch > 126) bad = 1;
            else cmd_buf[pos++] = ch;
        }
    }
}
''' + s[b:]
p.write_text(s)
