/*
 * vnc-servidor.c — Brisa VNC Servidor 0.1 (18/12/2026): deixa ver e controlar o tablet pelo computador.
 * Liga/desliga o x11vnc na tela do tablet (:0, porta 5900) com uma senha NOVA a cada vez (6 dígitos, mostrada aqui;
 * nunca gravada além do arquivo temporário do x11vnc em /tmp, apagado ao desligar). Opção "só ver".
 * O x11vnc continua ligado com o app fechado (fecha pelo botão Desligar).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <cairo/cairo-xlib.h>
#include <fcntl.h>
#include <time.h>
#include <sys/select.h>
#include <sys/stat.h>
#include "estacao.h"

static Display *d; static Window win; static int W = 800, H = 440;
static cairo_surface_t *sup; static cairo_t *cr;
static char senha[8], msg[160]; static int so_ver;

#include <dirent.h>
static int ligado(void) {   /* procura o x11vnc no /proc (sem processo novo a cada 5 s) */
    DIR *dp = opendir("/proc"); struct dirent *de; int achou = 0; if (!dp) return 0;
    while (!achou && (de = readdir(dp))) {
        if (de->d_name[0] < '0' || de->d_name[0] > '9') continue;
        char c[64], n[32] = ""; snprintf(c, sizeof c, "/proc/%s/comm", de->d_name);
        FILE *f = fopen(c, "r"); if (f) { if (fgets(n, sizeof n, f)) achou = !strncmp(n, "x11vnc", 6); fclose(f); }
    }
    closedir(dp); return achou;
}
static void liga(void) {
    unsigned v = 0; int f = open("/dev/urandom", O_RDONLY); if (f >= 0) { if (read(f, &v, sizeof v) != sizeof v) v = time(NULL); close(f); }
    snprintf(senha, sizeof senha, "%06u", v % 1000000);
    char cmd[300];
    snprintf(cmd, sizeof cmd, "umask 077; x11vnc -storepasswd %s /tmp/vnc-senha >/dev/null 2>&1", senha);
    if (est_sistema(cmd) != 0) { snprintf(msg, sizeof msg, "Falhou: x11vnc não instalado?"); senha[0] = 0; return; }
    snprintf(cmd, sizeof cmd, "x11vnc -display :0 -rfbauth /tmp/vnc-senha -rfbport 5900 -forever -shared -bg -quiet -noxdamage -noshm -noipv6 %s -o /tmp/x11vnc.log",
             so_ver ? "-viewonly" : "");
    est_sistema(cmd);
    FILE *g = fopen("/tmp/vnc-senha.txt", "w"); if (g) { fchmod(fileno(g), 0600); fprintf(g, "%s %d\n", senha, so_ver); fclose(g); }
    msg[0] = 0;
}
static void desliga(void) {
    est_sistema("killall x11vnc 2>/dev/null; rm -f /tmp/vnc-senha /tmp/vnc-senha.txt");
    senha[0] = 0;
}
static void desenha(void) {
    tema_carrega(); zonas_limpa();
    cairo_push_group(cr); est_fundo(cr, W, H);
    int on = ligado();
    if (on && !senha[0]) {   /* app reaberto com o servidor ligado: a senha está no /tmp */
        FILE *g = fopen("/tmp/vnc-senha.txt", "r"); if (g) { if (fscanf(g, "%7s %d", senha, &so_ver) < 1) senha[0] = 0; fclose(g); }
    }
    est_cartao(cr, 20, 16, W - 40, H - 32, 0);
    est_cor(cr, on ? T.ok : T.texto2, 1); cairo_arc(cr, 58, 58, 12, 0, 2 * M_PI); cairo_fill(cr);
    est_cor(cr, T.texto, 1); est_texto(cr, on ? "Compartilhamento LIGADO" : "Compartilhamento desligado", 82, 66, 20, 1, 0, W - 140);
    char ip[64] = ""; est_wifi("ip", ip, sizeof ip);
    if (on) {
        char l[160];
        est_cor(cr, T.texto2, 1); est_texto(cr, "No computador, abra um visualizador VNC (Remmina, TigerVNC…) e conecte em:", 46, 110, 14, 0, 0, W - 92);
        snprintf(l, sizeof l, "%s:5900", ip[0] ? ip : "(sem Wi-Fi)");
        est_cor(cr, T.texto, 1); est_texto(cr, "Endereço", 46, 150, 13, 0, 0, 0); est_texto(cr, l, 46, 184, 26, 1, 0, W - 92);
        est_texto(cr, "Senha", 46, 222, 13, 0, 0, 0); est_texto(cr, senha[0] ? senha : "?", 46, 258, 30, 1, 0, W - 92);
        est_cor(cr, T.texto2, 1); est_texto(cr, so_ver ? "Modo só ver: o computador não mexe no tablet." : "O computador pode tocar e digitar no tablet.", 46, 290, 13, 0, 0, W - 92);
        est_botao(cr, W / 2 - 130, H - 96, 260, 60, "Desligar", T.perigo, 18); zona(W / 2 - 130, H - 96, 260, 60, 1);
    } else {
        est_cor(cr, T.texto2, 1);
        est_texto(cr, "Deixa ver e controlar este tablet por um computador da rede (VNC).", 46, 112, 14, 0, 0, W - 92);
        est_texto(cr, "A cada vez que ligar, uma senha nova aparece aqui.", 46, 136, 14, 0, 0, W - 92);
        est_cor(cr, T.texto, 1); est_texto(cr, "Só ver (sem controle)", 46, 196, 16, 1, 0, W - 200);
        double cx = W - 46 - 54, cy = 190;
        est_cor(cr, so_ver ? T.ok : T.texto2, so_ver ? 1 : 0.45); est_ret(cr, cx, cy - 15, 54, 30, 15); cairo_fill(cr);
        est_cor(cr, "#ffffff", 1); cairo_arc(cr, so_ver ? cx + 39 : cx + 15, cy, 11, 0, 2 * M_PI); cairo_fill(cr);
        zona(40, 166, W - 80, 52, 2);
        est_botao(cr, W / 2 - 130, H - 96, 260, 60, "Ligar", T.ok, 18); zona(W / 2 - 130, H - 96, 260, 60, 3);
        if (msg[0]) { est_cor(cr, T.perigo, 1); est_texto(cr, msg, W / 2, H - 112, 13, 1, 1, W - 80); }
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr); cairo_surface_flush(sup); XFlush(d);
}
int main(void) {
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();
    if (est_ja_aberto(d, "vnc-servidor")) return 0;
    int scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, WhitePixel(d, scr));
    est_janela_app(d, win, "Brisa VNC Servidor", "vnc-servidor");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    int alvo = -1; XEvent e;
    for (;;) {
        while (!XPending(d)) {   /* redesenha a cada 5 s (estado do x11vnc, IP) */
            fd_set fs; FD_ZERO(&fs); FD_SET(ConnectionNumber(d), &fs); struct timeval tv = {5, 0};
            if (select(ConnectionNumber(d) + 1, &fs, NULL, NULL, &tv) == 0) desenha();
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == ButtonPress && e.xbutton.button == 1) { alvo = zona_em(e.xbutton.x, e.xbutton.y); if (alvo >= 0) { est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d); } }
        else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (z == alvo) { if (z == 1) desliga(); else if (z == 2) so_ver = !so_ver; else if (z == 3) { liga(); usleep(800000); } }
            alvo = -1; desenha();
        }
    }
    return 0;
}
