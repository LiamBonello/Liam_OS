#include "fb_terminal.h"

#define COLS_MAX 100U
#define ROWS_MAX 30U
#define GLYPH_W 5U
#define GLYPH_H 7U
#define CELL_W 6U
#define CELL_H 9U

/* Compact 5x7 ASCII lettering. Each row is a five-bit pixel mask. */
static const u8 glyphs[95][7] = {
    [' '-' ']={0,0,0,0,0,0,0}, ['!'-' ']={4,4,4,4,4,0,4}, ['"'-' ']={10,10,10,0,0,0,0},
    ['#'-' ']={10,31,10,10,31,10,0}, ['$'-' ']={4,15,20,14,5,30,4}, ['%'-' ']={24,25,2,4,8,19,3},
    ['&'-' ']={12,18,20,8,21,18,13}, ['\''-' ']={4,4,8,0,0,0,0}, ['('-' ']={2,4,8,8,8,4,2},
    [')'-' ']={8,4,2,2,2,4,8}, ['*'-' ']={0,21,14,31,14,21,0}, ['+'-' ']={0,4,4,31,4,4,0},
    [','-' ']={0,0,0,0,0,4,8}, ['-'-' ']={0,0,0,31,0,0,0}, ['.'-' ']={0,0,0,0,0,0,4},
    ['/'-' ']={1,2,4,4,8,16,0},
    ['0'-' ']={14,17,19,21,25,17,14}, ['1'-' ']={4,12,4,4,4,4,14}, ['2'-' ']={14,17,1,6,8,16,31},
    ['3'-' ']={30,1,1,14,1,1,30}, ['4'-' ']={2,6,10,18,31,2,2}, ['5'-' ']={31,16,16,30,1,1,30},
    ['6'-' ']={6,8,16,30,17,17,14}, ['7'-' ']={31,1,2,4,8,8,8}, ['8'-' ']={14,17,17,14,17,17,14},
    ['9'-' ']={14,17,17,15,1,2,12}, [':'-' ']={0,4,4,0,4,4,0}, [';'-' ']={0,4,4,0,4,4,8},
    ['<'-' ']={1,2,4,8,4,2,1}, ['='-' ']={0,0,31,0,31,0,0}, ['>'-' ']={16,8,4,2,4,8,16},
    ['?'-' ']={14,17,1,2,4,0,4}, ['@'-' ']={14,17,23,21,23,16,14},
    ['A'-' ']={14,17,17,31,17,17,17}, ['B'-' ']={30,17,17,30,17,17,30}, ['C'-' ']={14,17,16,16,16,17,14},
    ['D'-' ']={30,17,17,17,17,17,30}, ['E'-' ']={31,16,16,30,16,16,31}, ['F'-' ']={31,16,16,30,16,16,16},
    ['G'-' ']={14,17,16,23,17,17,15}, ['H'-' ']={17,17,17,31,17,17,17}, ['I'-' ']={14,4,4,4,4,4,14},
    ['J'-' ']={7,2,2,2,2,18,12}, ['K'-' ']={17,18,20,24,20,18,17}, ['L'-' ']={16,16,16,16,16,16,31},
    ['M'-' ']={17,27,21,21,17,17,17}, ['N'-' ']={17,25,21,19,17,17,17}, ['O'-' ']={14,17,17,17,17,17,14},
    ['P'-' ']={30,17,17,30,16,16,16}, ['Q'-' ']={14,17,17,17,21,18,13}, ['R'-' ']={30,17,17,30,20,18,17},
    ['S'-' ']={15,16,16,14,1,1,30}, ['T'-' ']={31,4,4,4,4,4,4}, ['U'-' ']={17,17,17,17,17,17,14},
    ['V'-' ']={17,17,17,17,17,10,4}, ['W'-' ']={17,17,17,21,21,27,17}, ['X'-' ']={17,17,10,4,10,17,17},
    ['Y'-' ']={17,17,10,4,4,4,4}, ['Z'-' ']={31,1,2,4,8,16,31}, ['['-' ']={14,8,8,8,8,8,14},
    ['\\'-' ']={16,8,4,4,2,1,0}, [']'-' ']={14,2,2,2,2,2,14}, ['^'-' ']={4,10,17,0,0,0,0},
    ['_'-' ']={0,0,0,0,0,0,31}, ['`'-' ']={8,4,2,0,0,0,0},
    ['a'-' ']={0,0,14,1,15,17,15}, ['b'-' ']={16,16,22,25,17,17,30}, ['c'-' ']={0,0,14,17,16,17,14},
    ['d'-' ']={1,1,13,19,17,17,15}, ['e'-' ']={0,0,14,17,31,16,14}, ['f'-' ']={6,9,8,30,8,8,8},
    ['g'-' ']={0,0,15,17,15,1,14}, ['h'-' ']={16,16,22,25,17,17,17}, ['i'-' ']={4,0,12,4,4,4,14},
    ['j'-' ']={2,0,6,2,2,18,12}, ['k'-' ']={16,16,18,20,24,20,18}, ['l'-' ']={12,4,4,4,4,4,14},
    ['m'-' ']={0,0,26,21,21,21,21}, ['n'-' ']={0,0,22,25,17,17,17}, ['o'-' ']={0,0,14,17,17,17,14},
    ['p'-' ']={0,0,30,17,30,16,16}, ['q'-' ']={0,0,15,17,15,1,1}, ['r'-' ']={0,0,22,25,16,16,16},
    ['s'-' ']={0,0,15,16,14,1,30}, ['t'-' ']={8,8,30,8,8,9,6}, ['u'-' ']={0,0,17,17,17,19,13},
    ['v'-' ']={0,0,17,17,17,10,4}, ['w'-' ']={0,0,17,17,21,21,10}, ['x'-' ']={0,0,17,10,4,10,17},
    ['y'-' ']={0,0,17,17,15,1,14}, ['z'-' ']={0,0,31,2,4,8,31}, ['{'-' ']={2,4,4,8,4,4,2},
    ['|'-' ']={4,4,4,4,4,4,4}, ['}'-' ']={8,4,4,2,4,4,8}, ['~'-' ']={0,0,9,22,0,0,0}
};

static struct x86_64_framebuffer_state surface;
static u8 cells[ROWS_MAX][COLS_MAX];
static u32 rows, cols, row, col, scale, foreground, background, ready, status_reserved;

static void draw(u32 y, u32 x)
{
    const u8 *glyph = glyphs[cells[y][x] - ' '];
    for (u32 gy = 0; gy < CELL_H; ++gy) {
        for (u32 gx = 0; gx < CELL_W; ++gx) {
            u32 color = (gy < GLYPH_H && gx < GLYPH_W && (glyph[gy] & (1U << (GLYPH_W-1U-gx)))) ? foreground : background;
            for (u32 sy = 0; sy < scale; ++sy) for (u32 sx = 0; sx < scale; ++sx)
                (void)x86_64_framebuffer_put_pixel(&surface, (x * CELL_W + gx) * scale + sx, (y * CELL_H + gy) * scale + sy, color);
        }
    }
}

static void next_row(void)
{
    u32 terminal_rows = rows - status_reserved;
    col = 0;
    if (row + 1U < terminal_rows) { ++row; return; }
    for (u32 y = 0; y + 1U < terminal_rows; ++y) for (u32 x = 0; x < cols; ++x) {
        u8 next = cells[y+1U][x];
        if (next != cells[y][x]) { cells[y][x] = next; draw(y, x); }
    }
    for (u32 x = 0; x < cols; ++x) if (cells[row][x] != ' ') { cells[row][x] = ' '; draw(row,x); }
}

u32 x86_64_fb_terminal_init(const struct x86_64_framebuffer_state *framebuffer)
{
    ready = 0;
    status_reserved = 0;
    if (!framebuffer || !framebuffer->initialized || framebuffer->width < CELL_W || framebuffer->height < CELL_H) return 0;
    surface = *framebuffer;
    scale = surface.width >= 1600U && surface.height >= 900U ? 3U : surface.width >= 640U && surface.height >= 480U ? 2U : 1U;
    cols = surface.width / (CELL_W * scale);
    rows = surface.height / (CELL_H * scale);
    if (cols > COLS_MAX) cols = COLS_MAX;
    if (rows > ROWS_MAX) rows = ROWS_MAX;
    if (!cols || !rows) return 0;
    foreground = x86_64_framebuffer_rgb(&surface, 230U, 239U, 250U);
    background = x86_64_framebuffer_rgb(&surface, 12U, 18U, 28U);
    row = col = 0U;
    for (u32 y = 0; y < rows; ++y) for (u32 x = 0; x < cols; ++x) cells[y][x] = ' ';
    if (!x86_64_framebuffer_fill_rect(&surface, 0, 0, surface.width, surface.height, background)) return 0;
    ready = 1U;
    return 1U;
}

void x86_64_fb_terminal_write(const char *text, u64 size)
{
    if (!ready || !text) return;
    for (u64 n = 0; n < size; ++n) {
        u8 c = (u8)text[n];
        if (c == '\n') { next_row(); continue; }
        if (c == '\r') { col = 0; continue; }
        if (c == '\b' || c == 127U) {
            if (col) --col;
            else if (row) { --row; col = cols-1U; }
            cells[row][col] = ' '; draw(row,col); continue;
        }
        if (c < ' ') continue;
        if (c > '~') c = '?';
        if (col == cols) next_row();
        cells[row][col] = c;
        draw(row,col);
        ++col;
    }
}

void x86_64_fb_terminal_status(const char *text, u64 size)
{
    if (!ready || !text || row + 1U >= rows) return;
    status_reserved = 1U;
    u32 status_row = rows - 1U;
    for (u32 x = 0U; x < cols; ++x) {
        u8 c = x < size ? (u8)text[x] : (u8)' ';
        if (c < ' ' || c > '~') c = '?';
        if (cells[status_row][x] != c) {
            cells[status_row][x] = c;
            draw(status_row, x);
        }
    }
}
