/*
 * vnc.c — Brisa VNC 0.1 (18/12/2026): cliente VNC de toque (ver e controlar outro computador pelo tablet).
 * libvncclient (do libvncserver) faz o protocolo; a imagem é desenhada com cairo.
 * Tela de conexão: endereço (host ou host:porta; porta 5900 se não disser), senha (olho; NUNCA gravada) e a lista
 * dos últimos endereços (/root/.estacao/vnc-enderecos, sem senha).
 * Na sessão: Ajustar (a tela remota inteira cabe) ou 1:1 (tamanho real; arrastar move a vista).
 *   tocar = clique; segurar = botão direito; arrastar (em Ajustar) = arrastar com o botão apertado;
 *   ▲ ▼ = roda do mouse; ⌨ = teclado (as teclas vão para o computador remoto).
 */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <rfb/rfbclient.h>
#include <sys/select.h>
#include <sys/time.h>
#include <stdarg.h>
#include <sys/stat.h>
#include "estacao.h"

#define TOPO 56
#define MAXEND 8
static Display *d; static Window win; static int W = 800, H = 440, scr;
static cairo_surface_t *sup; static cairo_t *cr;
static rfbClient *cli; static cairo_surface_t *fb; static int sessao, ajustar = 1, sujo, teclado_on;
static double esc = 1, ox, oy, px0, py0;   /* escala e deslocamento da vista; px0/py0: canto (modo 1:1) */
static char endereco[128], senha[128], msg[200]; static int campo_ativo = -1;   /* 0 = endereço, 1 = senha */
static char ends[MAXEND][128]; static int nends;
static void desenha(void);

static const char *arq_end(void) { static char a[200]; snprintf(a, sizeof a, "%s/.estacao/vnc-enderecos", getenv("HOME") ? getenv("HOME") : "/root"); return a; }
static void le_ends(void) {
    FILE *f = fopen(arq_end(), "r"); nends = 0; if (!f) return;
    while (nends < MAXEND && fgets(ends[nends], sizeof ends[0], f)) { ends[nends][strcspn(ends[nends], "\r\n")] = 0; if (ends[nends][0]) nends++; }
    fclose(f);
}
static void grava_end(const char *e) {   /* o mais recente primeiro, sem repetir */
    char novo[MAXEND][128]; int n = 0; snprintf(novo[n++], 128, "%s", e);
    for (int i = 0; i < nends && n < MAXEND; i++) if (strcmp(ends[i], e)) snprintf(novo[n++], 128, "%s", ends[i]);
    char dir[200]; snprintf(dir, sizeof dir, "%s/.estacao", getenv("HOME") ? getenv("HOME") : "/root"); mkdir(dir, 0700);
    FILE *f = fopen(arq_end(), "w"); if (!f) return;
    for (int i = 0; i < n; i++) fprintf(f, "%s\n", novo[i]);
    fclose(f); le_ends();
}

/* ---- libvncclient ---- */
static rfbBool aloca_fb(rfbClient *c) {
    free(c->frameBuffer); c->frameBuffer = calloc((size_t)c->width * c->height, 4);
    if (fb) cairo_surface_destroy(fb);
    fb = cairo_image_surface_create_for_data(c->frameBuffer, CAIRO_FORMAT_RGB24, c->width, c->height, c->width * 4);
    c->format.bitsPerPixel = 32; c->format.depth = 24; c->format.trueColour = TRUE; c->format.bigEndian = FALSE;
    c->format.redShift = 16; c->format.greenShift = 8; c->format.blueShift = 0;
    c->format.redMax = c->format.greenMax = c->format.blueMax = 255;
    SetFormatAndEncodings(c);
    sujo = 1; return TRUE;
}
static void atualizou(rfbClient *c, int x, int y, int w, int h) { (void)c; (void)x; (void)y; (void)w; (void)h; sujo = 1; }
static char *pede_senha(rfbClient *c) { (void)c; char *s = strdup(senha); memset(senha, 0, sizeof senha); return s; }
static void erro_log(const char *fmt, ...) {
    va_list a; va_start(a, fmt); char t[200]; vsnprintf(t, sizeof t, fmt, a); va_end(a);
    t[strcspn(t, "\n")] = 0; if (t[0]) snprintf(msg, sizeof msg, "%s", t);
}
static void nada_log(const char *fmt, ...) {   /* VNC_LOG=1: registro do protocolo em /tmp/vnc.log */
    if (!getenv("VNC_LOG")) return;
    FILE *f = fopen("/tmp/vnc.log", "a"); if (!f) return;
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a); fclose(f);
}

static void desconecta(void) {
    if (cli) { rfbClientCleanup(cli); cli = NULL; }
    if (fb) { cairo_surface_destroy(fb); fb = NULL; }
    sessao = 0; if (teclado_on) { est_executa("teclado esconder"); teclado_on = 0; }
}
static void conecta(void) {
    char host[128]; int porta = 5900;
    snprintf(host, sizeof host, "%s", endereco);
    char *dp = strrchr(host, ':'); if (dp) { int p = atoi(dp + 1); *dp = 0; porta = p < 100 ? 5900 + p : p; }   /* host:1 = 5901 */
    if (!host[0]) { snprintf(msg, sizeof msg, "Digite o endereço do computador"); return; }
    msg[0] = 0;
    rfbClientLog = nada_log; rfbClientErr = erro_log;
    snprintf(msg, sizeof msg, "Conectando em %s:%d…", host, porta); desenha(); msg[0] = 0;
    cli = rfbGetClient(8, 3, 4);
    cli->MallocFrameBuffer = aloca_fb; cli->GotFrameBufferUpdate = atualizou; cli->GetPassword = pede_senha;
    cli->canHandleNewFBSize = TRUE; cli->appData.encodingsString = "tight zrle ultra copyrect hextile zlib corre rre raw";
    cli->appData.compressLevel = 6; cli->appData.qualityLevel = 5;
    cli->serverHost = strdup(host); cli->serverPort = porta;
    int argc = 0;
    if (!rfbInitClient(cli, &argc, NULL)) {   /* (rfbInitClient libera o cliente se falhar) */
        cli = NULL; if (!msg[0]) snprintf(msg, sizeof msg, "Não conectou em %s:%d", host, porta);
        memset(senha, 0, sizeof senha); return;
    }
    memset(senha, 0, sizeof senha);
    grava_end(endereco); sessao = 1; ajustar = 1; px0 = py0 = 0; sujo = 1; campo_ativo = -1; est_executa("teclado esconder");
}

/* ---- desenho ---- */
static void barra_sessao(void) {
    est_cor(cr, T.barra, 1); cairo_rectangle(cr, 0, 0, W, TOPO); cairo_fill(cr);
    /* F6b (24/12): no retrato (W < 600) os botões encolhem (alvos ≥ 48 px) e sobra lugar para o nome */
    int e = W < 600; double x = 6, y = 4, h = 48, bd = e ? 100 : 120, ba = e ? 84 : 110, bs = e ? 50 : 58, bt = e ? 54 : 64;
    const char *rd = "Desconectar"; if (est_mede(cr, rd, 13, 1) > bd - 10) rd = "Sair";   /* retrato a 140%: sem "Descone…" */
    est_botao(cr, x, y, bd, h, rd, T.perigo, 13); zona(x, y, bd, h, 1); x += bd + 6;
    est_botao(cr, x, y, ba, h, ajustar ? "Ajustar" : "1:1", "#5b7894", 14); zona(x, y, ba, h, 2); x += ba + 6;
    est_botao(cr, x, y, bs, h, "▲", "#5b7894", 16); zona(x, y, bs, h, 3); x += bs + 6;
    est_botao(cr, x, y, bs, h, "▼", "#5b7894", 16); zona(x, y, bs, h, 4); x += bs + 6;
    est_botao(cr, x, y, bt, h, "", teclado_on ? T.destaque : "#5b7894", 14); est_glifo(cr, "teclado", x + bt / 2, y + 24, 30, "#ffffff", 1); zona(x, y, bt, h, 5); x += bt + 6;
    est_cor(cr, T.barra_txt, 1); est_texto(cr, cli && cli->desktopName ? cli->desktopName : endereco, x + 6, y + 30, 13, 1, 0, W - x - 12);
}
static int previa_barra;   /* prévia (VNC_TELA=barra): só a barra da sessão, sem libvncclient */
static void desenha(void) {
    tema_carrega(); zonas_limpa();
    cairo_push_group(cr);
    if (previa_barra) { est_cor(cr, "#000000", 1); cairo_paint(cr); barra_sessao(); }
    else if (sessao && fb) {
        est_cor(cr, "#000000", 1); cairo_paint(cr);
        int vw = W, vh = H - TOPO, fw = cli->width, fh = cli->height;
        if (ajustar) { esc = fmin((double)vw / fw, (double)vh / fh); ox = (vw - fw * esc) / 2; oy = TOPO + (vh - fh * esc) / 2; }
        else {
            esc = 1; if (px0 > fw - vw) px0 = fw - vw; if (py0 > fh - vh) py0 = fh - vh; if (px0 < 0) px0 = 0; if (py0 < 0) py0 = 0;
            ox = fw < vw ? (vw - fw) / 2 : -px0; oy = TOPO + (fh < vh ? (vh - fh) / 2 : -py0);
        }
        cairo_save(cr); cairo_rectangle(cr, 0, TOPO, W, H - TOPO); cairo_clip(cr);
        cairo_translate(cr, ox, oy); cairo_scale(cr, esc, esc);
        cairo_set_source_surface(cr, fb, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(cr), esc < 1 ? CAIRO_FILTER_GOOD : CAIRO_FILTER_FAST);
        cairo_paint(cr); cairo_restore(cr);
        barra_sessao();
    } else {   /* tela de conexão */
        est_fundo(cr, W, H);
        est_cor(cr, T.texto, 1); est_texto(cr, "Conectar a um computador (VNC)", 20, 34, 18, 1, 0, W - 40);
        /* F6b (24/12): no retrato o "Conectar" vai para baixo dos campos, na largura toda (os campos ganham a linha) */
        int estreito = W < 600;
        double x = 20, y = 52, cw = estreito ? W - 40 : W - 40 - 190, ks = est_tem_senhas() ? 48 : 0;   /* ks: espaço da 🔑 do Senhas */
        double rg = EST_FONTE > 1 ? 12 * (EST_FONTE - 1) : 0;   /* acima de 100%: o rótulo de cima cresce, a fileira também */
        for (int k = 0; k < 2; k++, y += 62 + rg) {
            const char *rot = k ? "Senha (não é gravada)" : "Endereço (ex.: 192.168.0.20 ou 192.168.0.20:1)";
            if (!k && est_mede(cr, rot, 12, 0) > cw) rot = "Endereço (ex.: 192.168.0.20:1)";   /* sem "…" no exemplo */
            est_cor(cr, T.texto2, 1); est_texto(cr, rot, x, y + 12, 12, 0, 0, cw);
            est_cor(cr, T.cartao, 1); est_ret(cr, x, y + 18, k ? cw - 54 - ks : cw, 42, 10); cairo_fill(cr);
            if (campo_ativo == k) { est_cor(cr, T.destaque, 1); cairo_set_line_width(cr, 2); est_ret(cr, x + 1, y + 19, (k ? cw - 54 - ks : cw) - 2, 40, 9); cairo_stroke(cr); }
            char vis[140]; const char *t = k ? senha : endereco;
            if (k && !est_ver_senha) { size_t n = strlen(senha); if (n > 40) n = 40; for (size_t i = 0; i < n; i++) vis[i] = '*'; vis[n] = 0; t = vis; }
            int er = EST_TEXTO_RESPONSIVO; EST_TEXTO_RESPONSIVO = 0;   /* campo em edição: só encolhe (como antes) */
            est_cor(cr, T.texto, 1); est_texto(cr, t, x + 10, y + 46, 16, 0, 0, cw - 70 - (k ? ks : 0));
            EST_TEXTO_RESPONSIVO = er;
            zona(x, y + 18, k ? cw - 54 - ks : cw, 42, 10 + k);
            if (k) { cairo_new_path(cr); est_olho(cr, x + cw - 46, y + 18, 42); zona(x + cw - 46, y + 18, 46, 42, 12); }
            if (k && ks) { cairo_new_path(cr); est_chave(cr, x + cw - 94, y + 18, 42); zona(x + cw - 94, y + 18, 46, 42, 16); }   /* 🔑 do Senhas */
        }
        if (estreito) { est_botao(cr, 20, y, W - 40, 56, "Conectar", T.ok, 18); zona(20, y, W - 40, 56, 15); y += 64; }
        else { est_botao(cr, W - 20 - 170, 70, 170, 100, "Conectar", T.ok, 18); zona(W - 20 - 170, 70, 170, 100, 15); }
        if (msg[0]) { est_cor(cr, T.perigo, 1); y += est_texto_caixa(cr, msg, 20, y + 14 - 0.95 * 13 * EST_FONTE, W - 40, 13, 1, 3, 0) - est_entrelinha(13); }
        y += 26;
        double g = EST_FONTE > 1 ? EST_FONTE : 1;   /* acima de 100% a lista desce o que o texto cresceu */
        if (nends) { est_cor(cr, T.texto2, 1); est_texto(cr, "Recentes (tocar preenche o endereço)", 20, y + 8 * g, 12, 0, 0, W - 40); y += 14 * g; }
        for (int i = 0; i < nends && y + 50 < H; i++, y += 52) {
            est_cartao(cr, 20, y, W - 40, 46, 0); zona(20, y, W - 40 - 110, 46, 100 + i);
            est_cor(cr, T.texto, 1); est_texto(cr, ends[i], 34, y + 29, 15, 1, 0, W - 40 - 14 - 110);
            est_botao(cr, W - 20 - 100, y + 4, 92, 38, "Esquecer", "#5b7894", 12); zona(W - 20 - 100, y + 4, 92, 38, 200 + i);
        }
        est_mt_desenha(cr, W, H);
    }
    cairo_pop_group_to_source(cr); cairo_paint(cr);
    cairo_surface_flush(sup); if (d) XFlush(d); sujo = 0;
}

/* ---- entrada ---- */
static int remoto(int x, int y, int *rx, int *ry) {
    if (!cli || y < TOPO) return 0;
    *rx = (int)((x - ox) / esc); *ry = (int)((y - oy) / esc);
    if (*rx < 0) *rx = 0; if (*ry < 0) *ry = 0; if (*rx >= cli->width) *rx = cli->width - 1; if (*ry >= cli->height) *ry = cli->height - 1;
    return 1;
}
static void clique(int x, int y, int botao) {
    int rx, ry; if (!remoto(x, y, &rx, &ry)) return;
    SendPointerEvent(cli, rx, ry, 0); SendPointerEvent(cli, rx, ry, botao); SendPointerEvent(cli, rx, ry, 0);
}
static void latin1_utf8(const char *s, int n, char *o, size_t on) {
    size_t k = 0;
    for (int i = 0; i < n && k + 3 < on; i++) { unsigned char c = (unsigned char)s[i]; if (c < 0x80) o[k++] = (char)c; else { o[k++] = (char)(0xC0 | c >> 6); o[k++] = (char)(0x80 | (c & 0x3F)); } }
    o[k] = 0;
}
static void tecla_campo(XKeyEvent *ke) {
    char b[16]; KeySym ks = 0; int n = XLookupString(ke, b, sizeof b, &ks, NULL);
    char *c = campo_ativo ? senha : endereco; size_t cap = campo_ativo ? sizeof senha : sizeof endereco;
    if (est_tecla_colar(ke)) { est_cola(d, win, c, cap); return; }
    if (ks == XK_Return || ks == XK_KP_Enter) { if (campo_ativo == 0) campo_ativo = 1; else { campo_ativo = -1; desenha(); conecta(); } return; }
    if (ks == XK_Tab) { campo_ativo = !campo_ativo; return; }
    if (ks == XK_BackSpace) { size_t l = strlen(c); while (l > 0 && ((unsigned char)c[l - 1] & 0xC0) == 0x80) l--; if (l > 0) l--; c[l] = 0; return; }
    if (n > 0 && (unsigned char)b[0] >= 0x20 && b[0] != 0x7f && !(ke->state & ControlMask)) {
        char u[40]; latin1_utf8(b, n, u, sizeof u); if (strlen(c) + strlen(u) < cap) strcat(c, u);
    }
}

int main(void) {
    EST_TEXTO_RESPONSIVO = 1;   /* F6b (24/12): rótulos com limite abreviam / "…" em vez de encolher sem fim */
    if (getenv("VNC_PNG")) {   /* prévia sem X e sem rede (F6b): VNC_TELA = form | erro | barra; recentes de $HOME/.estacao */
        tema_carrega(); const char *tl = getenv("VNC_TELA") ? getenv("VNC_TELA") : "form";
        if (getenv("VNC_W")) W = atoi(getenv("VNC_W"));
        if (getenv("VNC_H")) H = atoi(getenv("VNC_H"));
        sup = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H); cr = cairo_create(sup);
        le_ends(); snprintf(endereco, sizeof endereco, "192.168.0.20:1"); snprintf(senha, sizeof senha, "segredo1");
        if (!strcmp(tl, "barra")) { previa_barra = 1; snprintf(endereco, sizeof endereco, "Área de trabalho do computador da sala (alan-desktop)"); }
        else if (!strcmp(tl, "erro")) { campo_ativo = 0; snprintf(msg, sizeof msg, "Não conectou em 192.168.0.20:5901: a conexão foi recusada pelo computador (o servidor VNC está ligado?)"); }
        desenha(); cairo_surface_write_to_png(sup, getenv("VNC_PNG")); return 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    tema_carrega();
    if (est_ja_aberto(d, "vnc")) return 0;
    scr = DefaultScreen(d); W = DisplayWidth(d, scr); H = DisplayHeight(d, scr);
    win = XCreateSimpleWindow(d, RootWindow(d, scr), 0, 0, W, H, 0, 0, BlackPixel(d, scr));
    est_janela_app(d, win, "Brisa VNC", "vnc");
    XSelectInput(d, win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | StructureNotifyMask | KeyPressMask | KeyReleaseMask);
    XMapRaised(d, win);
    sup = cairo_xlib_surface_create(d, win, DefaultVisual(d, scr), W, H); cr = cairo_create(sup);
    le_ends();
    int alvo = -1, bx = 0, by = 0, arrasta = 0, segurando = 0; double p0x = 0, p0y = 0; XEvent e;
    struct timeval ult = {0, 0};
    for (;;) {
        while (!XPending(d)) {
            fd_set fs; FD_ZERO(&fs); int xf = ConnectionNumber(d), mx = xf; FD_SET(xf, &fs);
            if (sessao && cli && cli->sock >= 0) { FD_SET(cli->sock, &fs); if (cli->sock > mx) mx = cli->sock; }
            struct timeval tv = {0, sujo ? 30000 : 500000};
            int r = select(mx + 1, &fs, NULL, NULL, &tv);
            if (r > 0 && sessao && cli && FD_ISSET(cli->sock, &fs)) {
                if (!HandleRFBServerMessage(cli)) { desconecta(); snprintf(msg, sizeof msg, "A conexão caiu"); sujo = 1; }
            }
            struct timeval ag; gettimeofday(&ag, NULL);
            long dt = (ag.tv_sec - ult.tv_sec) * 1000 + (ag.tv_usec - ult.tv_usec) / 1000;
            if (sujo && dt >= 80) { desenha(); ult = ag; }   /* no máximo ~12 quadros/s: a escala custa CPU */
        }
        XNextEvent(d, &e);
        if (est_pediu_fechar(&e)) break;
        if (e.type == Expose && e.xexpose.count == 0) desenha();
        else if (e.type == ConfigureNotify && (e.xconfigure.width != W || e.xconfigure.height != H)) {
            W = e.xconfigure.width; H = e.xconfigure.height; cairo_xlib_surface_set_size(sup, W, H); desenha();
        } else if (e.type == KeyPress || e.type == KeyRelease) {
            if (sessao && cli) { KeySym ks = XLookupKeysym(&e.xkey, (e.xkey.state & ShiftMask) ? 1 : 0); if (ks) SendKeyEvent(cli, ks, e.type == KeyPress); }
            else if (e.type == KeyPress && campo_ativo >= 0) { tecla_campo(&e.xkey); desenha(); }
        } else if (e.type == ButtonPress && e.xbutton.button == 3) {   /* segurar o dedo (toque-longo) */
            if (sessao) { clique(e.xbutton.x, e.xbutton.y, rfbButton3Mask); segurando = 0; alvo = -2; }
            else if (campo_ativo >= 0) { est_mt_abre(e.xbutton.x, e.xbutton.y, campo_ativo == 1); desenha(); alvo = -2; }
        } else if (e.type == ButtonPress && e.xbutton.button == 1) {
            alvo = zona_em(e.xbutton.x, e.xbutton.y); bx = e.xbutton.x; by = e.xbutton.y; arrasta = 0; segurando = 0; p0x = px0; p0y = py0;
            if (alvo >= 0) { est_realca(cr, sup, e.xbutton.x, e.xbutton.y); XFlush(d); }
        } else if (e.type == MotionNotify) {
            while (XCheckTypedWindowEvent(d, win, MotionNotify, &e)) {}
            if (!sessao || alvo >= 0 || by < TOPO) continue;
            if (!arrasta && (abs(e.xmotion.x - bx) > 14 || abs(e.xmotion.y - by) > 14)) {
                arrasta = 1;
                if (ajustar) { int rx, ry; if (remoto(bx, by, &rx, &ry)) { SendPointerEvent(cli, rx, ry, 0); SendPointerEvent(cli, rx, ry, rfbButton1Mask); segurando = 1; } }
            }
            if (arrasta) {
                if (ajustar) { int rx, ry; if (remoto(e.xmotion.x, e.xmotion.y, &rx, &ry)) SendPointerEvent(cli, rx, ry, rfbButton1Mask); }
                else { px0 = p0x - (e.xmotion.x - bx); py0 = p0y - (e.xmotion.y - by); sujo = 1; }
            }
        } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
            int z = zona_em(e.xbutton.x, e.xbutton.y);
            if (est_mt.aberto) { if (alvo != -2) { char *c = campo_ativo == 1 ? senha : endereco; est_mt_toque(z, d, win, c, campo_ativo == 1 ? sizeof senha : sizeof endereco); } }
            else if (sessao && alvo < 0 && alvo != -2) {
                if (segurando) { int rx, ry; if (remoto(e.xbutton.x, e.xbutton.y, &rx, &ry)) SendPointerEvent(cli, rx, ry, 0); }
                else if (!arrasta) clique(e.xbutton.x, e.xbutton.y, rfbButton1Mask);
            } else if (z == alvo && z >= 0) {
                if (sessao) {
                    int rx = cli->width / 2, ry = cli->height / 2;
                    if (z == 1) desconecta();
                    else if (z == 2) ajustar = !ajustar;
                    else if (z == 3 || z == 4) { int m = z == 3 ? rfbButton4Mask : rfbButton5Mask; for (int k = 0; k < 3; k++) { SendPointerEvent(cli, rx, ry, m); SendPointerEvent(cli, rx, ry, 0); } }
                    else if (z == 5) { teclado_on = !teclado_on; if (teclado_on) est_foca(d, win); est_executa(teclado_on ? "teclado mostrar" : "teclado esconder"); }
                } else {
                    if (z == 10 || z == 11) { campo_ativo = z - 10; est_foca(d, win); est_executa("teclado mostrar"); }
                    else if (z == 12) est_ver_senha = !est_ver_senha;
                    else if (z == 16) { if (est_senha_do_cofre(d, win, senha, sizeof senha)) campo_ativo = 1; }
                    else if (z == 15) { campo_ativo = -1; est_executa("teclado esconder"); desenha(); conecta(); }
                    else if (z >= 100 && z < 100 + MAXEND) { snprintf(endereco, sizeof endereco, "%s", ends[z - 100]); campo_ativo = 1; est_foca(d, win); est_executa("teclado mostrar"); }
                    else if (z >= 200 && z < 200 + MAXEND) {
                        for (int i = z - 200; i < nends - 1; i++) memcpy(ends[i], ends[i + 1], sizeof ends[0]);
                        nends--; FILE *f = fopen(arq_end(), "w"); if (f) { for (int i = 0; i < nends; i++) fprintf(f, "%s\n", ends[i]); fclose(f); }
                    }
                }
            }
            alvo = -1; arrasta = 0; segurando = 0; sujo = 1; if (!sessao) desenha();
        }
    }
    desconecta(); memset(senha, 0, sizeof senha);
    return 0;
}
