#define _GNU_SOURCE /* for strcasestr */

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#if !WIN
#include <termios.h>
#else
#include <conio.h>
#include <windows.h>
#endif

#include <fcntl.h>
#include <ctype.h>
#include <stdarg.h>
#include <errno.h>

#include <stdbool.h>

/*
 * Support switch to shell mode  (need link readline library)
 * Define in makefile
 */
#if 0
# define SHELL_MODE
#endif

#if SHELL_MODE
#include <sys/types.h>
#include <sys/wait.h>
#include <readline/readline.h>
#endif

#define nil NULL
#define true 1
#define false 0
#define uchar unsigned char
#define ulong unsigned long

#define UNUSED __attribute__((unused))

#define todo(...) do {} while (0)

#define CMD_DBGASSERT(x, format, ...) do {\
	if (0 == x) {\
		fprintf(stderr, "\r\nAssert at %s:%d. ", __FILE__, __LINE__);\
		fprintf(stderr, format, ##__VA_ARGS__); fflush(stdout);\
	} \
} while (0)

void die(const char *msg)
{
	perror(msg);
	exit(EXIT_FAILURE);
}

/*********** Declarations **************/
extern void prompt(void);
extern int vty_used_len; /* record current cmdline's length */
extern int vty_cur_pos; /* record current cmdline's cursor position */
extern uchar vty_buffer[]; /*  cmdline buffer */

extern void cmd_handle_insert(int c);
extern void cmd_redraw_cmdline(void);
extern bool is_cmdline_empty(void);
extern void cmd_handle_backspace(void);
extern void cmd_handle_kill_line(void);
extern void cmd_handle_to_line_end(void);
extern void cmd_handle_delete(void);
extern int get_prompt_len(void);
extern int vty_prompt_color;
extern void set_prompt(const char *s);
extern void cmd_handle_clear_screen(void);
extern bool is_comments_line(void);

#if SHELL_MODE
extern int vty_mode;
#endif

#define Red    "\033[1;31m"
#define Green  "\033[1;32m"
#define Yellow "\033[1;33m"
#define Blue   "\033[1;34m"
#define Pink   "\033[1;35m"
#define Cyan   "\033[1;36m"
#define White  "\033[1;37m"
#define None   "\033[0m"
#define PRINT_FORMAT(a, b) __attribute__((format(printf, a, b)))
extern void cmd_printf(const char *fmt, ...) PRINT_FORMAT(1, 2);

extern void init_zlog(int max_line_count);
extern int32_t _zlog(const char *fmt, ...) PRINT_FORMAT(1, 2);
extern void show_zlog_cache(void);
extern void clear_zlog_cache(void);

#define zlog(enable, fmt, arg...)                                              \
  do {                                                                         \
    if (enable) {                                                              \
      _zlog("%s:%-3d@ " fmt, __func__, __LINE__, ##arg);                       \
    }                                                                          \
  } while (0)

extern bool debug_cmd;
extern bool debug_vty;

#define zlog_vty(fmt, arg...) do {\
	if (debug_vty) { \
		_zlog("debug_vty|%s|%d: " fmt, __func__, __LINE__, ##arg); \
	}\
} while (0)

#define zlog_cmd(fmt, arg...) do {\
	if (debug_cmd) { \
		_zlog("debug_cmd|%s|%d: " fmt, __func__, __LINE__, ##arg); \
	}\
} while (0)


/****** strcasestr for Windows ******/
#if WIN
char *strcasestr(const char *s, const char *find)
{
	/** Less code size, but quadratic performance in the worst case.  */
	char c, sc;
	size_t len;

	if ((c = *find++) != 0) {
		c = tolower((unsigned char)c);
		len = strlen(find);
		do {
			do {
				if ((sc = *s++) == 0) return (NULL);
			} while ((char)tolower((unsigned char)sc) != c);
		} while (strncasecmp(s, find, len) != 0);
		s--;
	}
	return ((char *)s);
}
#endif


/********** zlog  *************/
static struct {
	int size; /* max line count for zlog */
	char **buf_array;
	int cur_count; /* the count of lines number writed */
} zlog_manager;

/* one line record 256 bytes at most */
#define DBG_CACHE_LEN 256

void init_zlog(int max_line_count) {
	zlog_manager.size = max_line_count;
	zlog_manager.buf_array = (char **)calloc(1, sizeof(char *) * max_line_count);
	if (NULL == zlog_manager.buf_array) {
		fprintf(stderr,  Red "malloc memory for cache buffer failed\n" None);
		return;
	}

	for (int i = 0; i < max_line_count; ++i) {
		zlog_manager.buf_array[i] = (char *)calloc(1, DBG_CACHE_LEN);
	}
}

int32_t _zlog_va(const char *fmt, va_list ap) {
	va_list aq;
	int sz;
	char *buf;
	int cur_idx = zlog_manager.cur_count % zlog_manager.size;

	buf = zlog_manager.buf_array[cur_idx];
	memset(buf, 0, DBG_CACHE_LEN);

	va_copy(aq, ap);
	sz = vsnprintf((char *)buf, DBG_CACHE_LEN, fmt, aq);
	va_end(aq);

	if (sz > DBG_CACHE_LEN) {
		cmd_printf( Red
				"Warning: msg too long and be trancated, size %d > cache_line_len %d\n" None,
				sz, DBG_CACHE_LEN);
	}

	zlog_manager.cur_count++;
	return sz;
}

int32_t _zlog(const char *fmt, ...) {
	va_list ap;
	int ret;

	va_start(ap, fmt);
	ret = _zlog_va(fmt, ap);
	va_end(ap);

	return ret;
}

void show_zlog_cache(void) {
	int cur_idx = zlog_manager.cur_count % zlog_manager.size;
	int is_log_full = 0; /* whether log array is full now */

	if (0 == zlog_manager.cur_count) {
		cmd_printf("There is no any debug information\n");
		return;
	}

	if (zlog_manager.cur_count >= zlog_manager.size) {
		is_log_full = 1;
	}

	if (!is_log_full) {
		for (int i = 0; i < zlog_manager.cur_count; ++i) {
			cmd_printf("%s" None, zlog_manager.buf_array[i]);
		}
		return;
	}

	/* log array full */
	for (int i = cur_idx; i < zlog_manager.size; ++i) {
		cmd_printf("%s", zlog_manager.buf_array[i]);
	}

	if (cur_idx != 0) { /* printf from 0 to cur_idx - 1  */
		for (int i = 0; i < cur_idx; ++i) {
			cmd_printf("%s", zlog_manager.buf_array[i]);
		}
	}
}

void clear_zlog_cache(void) {
#if 0
	for (int i = 0; i < zlog_manager.size; ++i) {
		memset(zlog_manager.buf_array[i], 0, DBG_CACHE_LEN);
	}
#endif
	zlog_manager.cur_count = 0;
}








/********** cmd tree  *************/

#define MAX_TOKENS 64

typedef struct cmd_node_ cmd_node_st;
struct cmd_node_ {
	const char *keyword;
	cmd_node_st *head_child;
	cmd_node_st *sibling;
	const char *desc;
	void (*func)(void);
	uchar type; /* keyword, input { string }, etc... */
	size_t str_idx; /* the index in string params array */
	const char *user_defined_prog; /* for user-defined cmd, record the program for this node */
};

/* Split cmd line buffer into keyword array 'tokens[]' */
static int split_line(char *cmd_line, char *tokens[], int max_token_num) {
	int token_count = 0;
	int len = 0; /* cur array index */
	int in_word = 0; /* whether we are handling a word */

	/* while (cmd_line[len] != '\0' && token_count < max_token_num) { */
	while (len < vty_used_len && token_count < max_token_num) {
		if (!isspace(cmd_line[len])) { /* if not a space */
			if (!in_word) { /* if not in a word, means a new word starts here */
				tokens[token_count++] = &cmd_line[len]; /* record word start pos */
				in_word = 1; /* set in_word */
			}
		} else { /* meet a space */
			if (in_word) {  /* if in a word, means the word is finished */
				cmd_line[len] = '\0';  /* replace space as '\0' */
				in_word = 0; /* update in_word flag */
			}
		}
		len++;
	}

	/* handle the last word (if string end has no space) */
	if (in_word && token_count < max_token_num) {
		cmd_line[len] = '\0'; /* make sure the last word end with '\0' */
	}

	return token_count;
}

/****** Define cmd node macro ******/
#define cmd_var(cmd) cmd_var_##cmd

#define NODE_TYPE_KW 0
#define NODE_TYPE_STRING 1

#define CMD_NODE(cmd, child, sib, kw, desc, func) \
	cmd_node_st cmd_var(cmd) = {kw, child, sib, desc, func, NODE_TYPE_KW}

/* kw member is not used for String-Node */
#define CMD_NODE_STR(cmd, child, sib, desc, func, str_idx) \
	cmd_node_st cmd_var(cmd) = {" ", child, sib, desc, func, NODE_TYPE_STRING, str_idx}

#define none NULL


/****** Build cmd tree and callbacks******/
/* example callbacks */
void func_show_vrrp_brief(void)
{
	cmd_printf("Show VRRP informations:\n");
	cmd_printf("===============================================================================\n");
	cmd_printf("VRRP group 2:\n");
	cmd_printf("-------------------------------------------------------------------------------\n");
	cmd_printf("State  |  Virtual IP  |  Virtual Mac  |  Adv interval | Priority | Preemption |\n");
	cmd_printf("Master |  192.168.3.1 | 0000.5e00.0101|    1 sec      |    100   |  Enable    |\n");
	cmd_printf("-------------------------------------------------------------------------------\n");
	cmd_printf("===============================================================================\n");
}

void func_show_vrrp(void)
{
	cmd_printf("Show VRRP informations:\n");
	cmd_printf("VRRP group 2 -- Bound to interface eth0/1\n");
	cmd_printf("  State: Master\n");
	cmd_printf("  Virtual IP: 192.168.3.1\n");
	cmd_printf("  Virtual Mac: 0000.5e00.0101\n");
	cmd_printf("  Advertisement interval: 1 sec\n");
	cmd_printf("  Priority(Running): 100\n");
	cmd_printf("  Priority(Config): 100\n");
	cmd_printf("  Preemption: enabled | Delay Time: 0 sec\n");
	cmd_printf("  Master Down interval: 3.61 sec\n");
}

void func_show_sslproxy_exempt_ip(void)
{
	cmd_printf("show sslproxy_exempt_ip\n");
}

void func_show_sslproxy_state(void)
{
	cmd_printf("show sslproxy state\n");
}

void func_show_dhcp_relay2(void)
{
	cmd_printf("show dhcp relay2\n");
}

void func_show_dhcp_relay1(void)
{
	cmd_printf("show dhcp relay1\n");
}

void func_show_dhcp_server(void)
{
	cmd_printf("show dhcp server\n");
}

void func_show_dhcp_client(void)
{
	cmd_printf("show dhcp client\n");
}

void func_show_dhcp(void)
{
	cmd_printf("show dhcp all\n");
}


#define MAX_HISTORY 28
char *cmd_history_array[MAX_HISTORY] = {NULL}; /* max history count 64 */
int cmd_history_cur_pos = 0; /* cur array pos */
int cmd_history_insert_pos = 0; /* the insert pos */

void func_show_history(void)
{
	for (int i = 0; i < MAX_HISTORY; ++i) {
		if (nil == cmd_history_array[i]) {
			return;
		}
		cmd_printf(Yellow "%-2d" Blue " %s\n" None, i, cmd_history_array[i]);
	}
}

void  func_show_log_debug(void)
{
	show_zlog_cache();
}

void func_show_debug_status(void)
{
	cmd_printf("debug vty: %s\n", (debug_vty ? "enable": "disable"));
	cmd_printf("debug cmd: %s\n", (debug_cmd ? "enable": "disable"));
}

/* build cmd tree */
#if 1
CMD_NODE(dhcp_relay2, none, none, "relay2", "show DHCP relay2", func_show_dhcp_relay2);
CMD_NODE(dhcp_relay1, none, &cmd_var(dhcp_relay2), "relay1", "show DHCP relay1", func_show_dhcp_relay1);
CMD_NODE(dhcp_server, none, &cmd_var(dhcp_relay1), "server", "show DHCP server", func_show_dhcp_server);
#else
CMD_NODE(dhcp_relay, none, none, "relay", "show DHCP relay", func_show_dhcp_relay);
CMD_NODE(dhcp_server, none, &cmd_var(dhcp_relay), "server", "show DHCP server", func_show_dhcp_server);
#endif
CMD_NODE(dhcp_client, none, &cmd_var(dhcp_server), "client", "show DHCP client", func_show_dhcp_client);
CMD_NODE(dhcp, &cmd_var(dhcp_client), none, "dhcp", "show DHCP", func_show_dhcp);
CMD_NODE(vrrp_brief, none, none, "brief", "show VRRP briefly", func_show_vrrp_brief);
CMD_NODE(vrrp, &cmd_var(vrrp_brief), &cmd_var(dhcp), "vrrp", "show VRRP", func_show_vrrp);
CMD_NODE(sslproxy_state, none, none, "state", "Show SSLProxy state", func_show_sslproxy_state);
CMD_NODE(exempt_ip, none, &cmd_var(sslproxy_state), "exempt-ip", "Show SSLProxy exempt-ip", func_show_sslproxy_exempt_ip);
CMD_NODE(sslproxy, &cmd_var(exempt_ip), &cmd_var(vrrp), "sslproxy", "Show SSLProxy", nil);
CMD_NODE(show_history, none, &cmd_var(sslproxy), "history", "Show command history", func_show_history);
CMD_NODE(show_debug, none, &cmd_var(show_history), "debug", "Show logging debug status(Enable or Disable)", func_show_debug_status);
CMD_NODE(show_log_debug, none, none, "debug", "Show logging debug in memory", func_show_log_debug);
CMD_NODE(show_log, &cmd_var(show_log_debug), &cmd_var(show_debug), "logging", "Show logging information", none);
static void show_cmd_tree(void);
CMD_NODE(cmd_tree, none, &cmd_var(show_log), "cmd-tree", "Show cmd tree", show_cmd_tree);
CMD_NODE(root_show, &cmd_var(cmd_tree), none, "show", "Root show node desc", nil);


void func_rua_help()
{
	system("rua help");
}

void func_rua_version()
{
	system("rua -V");
}

void func_rua_mkinfo()
{
	system("rua mkinfo");
}

void func_rua_clean()
{
	system("rua clean");
}

CMD_NODE(rua_help, none, none, "help", "Rua help sub cmd", func_rua_help);
CMD_NODE(rua_version, none, &cmd_var(rua_help), "version", "Rua version sub cmd", func_rua_version);
CMD_NODE(rua_mkinfo, none, &cmd_var(rua_version), "mkinfo", "Rua mkinfo sub cmd", func_rua_mkinfo);
CMD_NODE(rua_clean, none, &cmd_var(rua_mkinfo), "clean", "Rua clean sub cmd", func_rua_clean);
CMD_NODE(root_rua, &cmd_var(rua_clean), none, "rua", "Rua command utils", nil);


void func_exit()
{
	cmd_printf(Red "ByeBye ...\n" None);
	exit(0);
}
CMD_NODE(root_exit, none, none, "exit", "Exit, understand?", func_exit);
CMD_NODE(root_quit, none, none, "quit", "Quit, you sure?", func_exit);

#define P_COLOR_G 0
#define P_COLOR_R 1
#define P_COLOR_B 2
#define P_COLOR_Y 3

void func_pcr(void)
{
	vty_prompt_color = P_COLOR_R;
}

void func_pcy(void)
{
	vty_prompt_color = P_COLOR_Y;
}

/*
 * To Store the cmd node string from user's input.
 * Support 32 string node for one cmdline now
 */
char *cmd_parser_string_array[32] = { nil };

const char *cmd_get_string(size_t str_index)
{
	if (str_index >= 32) {
		return nil;
	}
	return cmd_parser_string_array[str_index];
}

#define PROMPT_NAME_STR_INDEX 0
void func_set_prompt_name(void)
{
	const char *input = cmd_get_string(PROMPT_NAME_STR_INDEX);
	cmd_printf("You wanna change prompt into <%s>?\n", input);
	set_prompt(input);
}

CMD_NODE_STR(prompt_name_str, none, none, "Prompt name string", func_set_prompt_name, PROMPT_NAME_STR_INDEX);
CMD_NODE(prompt_name, &cmd_var(prompt_name_str), none, "name", "Set Prompt Content", nil);
CMD_NODE(prompt_color_yellow, none, none, "yellow", "Color Yellow", func_pcy);
CMD_NODE(prompt_color_red, none, &cmd_var(prompt_color_yellow), "red", "Color Red", func_pcr);
CMD_NODE(prompt_color, &cmd_var(prompt_color_red), &cmd_var(prompt_name), "color", "Set prompt color", nil);
CMD_NODE(root_prompt, &cmd_var(prompt_color), none, "prompt", "Set prompt color or content", nil);


void func_clear_logging_debug(void)
{
	clear_zlog_cache();
	cmd_printf("logging debug has been cleared\n");
}

void func_clear_screen(void)
{
#if 0
	system("clear");
#else
	/* see man clear, for details of E3 extension in which we can clear the scrollback buffer  */

	/* This prints the clear screen and move cursor to top-left corner control
    * characters for VT100 terminals. This means it will not work on
    * non-VT100 compliant terminals, namely Windows' cmd.exe, but should
    * work on anything unix-y. */
	cmd_printf("\033[H\033[2J\033[3J");
#endif
}

CMD_NODE(clear_logging_debug, none, none, "debug", "Clear the debug in memory", func_clear_logging_debug);
CMD_NODE(clear_logging, &cmd_var(clear_logging_debug), none, "logging", "Clear the logging information", nil);
CMD_NODE(root_clear, &cmd_var(clear_logging), none, "clear", "Clear the screen", func_clear_screen);


CMD_NODE(root_exec_user_cmd, none, none, "exec-user-cmd", "Exec user defined cmd node", nil);

UNUSED void add_cmd(cmd_node_st *cmd, cmd_node_st *parent)
{
	if (!parent->head_child || parent->head_child == none) {
		cmd_printf("%s: parent head child is nil or none, just put cmd into head_child\n", __func__);
		parent->head_child = cmd;
		return;
	}

	cmd_node_st *last_child = parent->head_child;
	if (last_child == cmd) {
		cmd_printf("%s: already added it as head_child\n", __func__);
		return;
	}

	zlog_cmd("%s: put cmd into a new sibling\n", __func__);
	while (last_child->sibling && last_child->sibling != none) {
		last_child = last_child->sibling;
		if (last_child == cmd) {
			zlog_cmd("%s: already added it as a sibling node\n", __func__);
			return;
		}
		continue;
	}
	last_child->sibling = cmd;
	return;
}


void func_add_user_cmd(void)
{
	UNUSED const char *user_cmd_name = cmd_get_string(0);
	UNUSED const char *user_cmd_program = cmd_get_string(1);

#if 1
#define Must(x) if (!(x)) exit(-1)

	cmd_node_st *name_node = malloc(sizeof(cmd_node_st));
	cmd_node_st *prog_node = malloc(sizeof(cmd_node_st));
	Must(nil != name_node);
	Must(nil != prog_node);

	name_node->desc = "User defined cmd node";
	name_node->head_child = prog_node;
	name_node->sibling = none;

	char *kw = calloc(1, strlen(user_cmd_name) + 1);
	char *prog = calloc(1, strlen(user_cmd_program) + 1);
	Must(kw != nil);
	Must(prog != nil);

	memcpy(kw, user_cmd_name, strlen(user_cmd_name) + 1);
	memcpy(prog, user_cmd_program, strlen(user_cmd_program) + 1);
	name_node->keyword = kw;
	name_node->user_defined_prog = prog;
	name_node->func = nil;

	add_cmd(name_node, &cmd_var(root_exec_user_cmd));

#undef Must
#endif
}

CMD_NODE_STR(user_cmd_program, none, none, "The program you wanna use", func_add_user_cmd, 1);
CMD_NODE_STR(user_cmd_name, &cmd_var(user_cmd_program), none, "Add user defined cmd node", nil, 0);
CMD_NODE(root_add_user_cmd, &cmd_var(user_cmd_name), none, "add-user-cmd", "Add user defined cmd node", nil);

void func_jia_version(void)
{
	system("jia version");
}

void func_jia_help(void)
{
	system("jia help");
}

CMD_NODE(jia_help, none, none, "help", "Jia help", func_jia_help);
CMD_NODE(jia_version, none, &cmd_var(jia_help), "version", "Jia version", func_jia_version);
CMD_NODE(root_jia, &cmd_var(jia_version), none, "jia", "Jia tool", nil);

bool debug_cmd = 0;
bool debug_vty = 0;

void func_debug_cmd(void)
{
	cmd_printf(Blue "%s debug cmd\n" None, (debug_cmd ? "Disable" : "Enable"));
	debug_cmd = ! debug_cmd;
}

void func_debug_vty(void)
{
	cmd_printf(Blue "%s debug vty\n" None, (debug_vty ? "Disable" : "Enable"));
	debug_vty = ! debug_vty;
}

CMD_NODE(debug_cmd, none, none, "cmd", "Enable/Disable debug cmd", func_debug_cmd);
CMD_NODE(debug_vty, none, &cmd_var(debug_cmd), "vty", "Enable/Disable debug vty", func_debug_vty);
CMD_NODE(root_debug, &cmd_var(debug_vty), none, "debug", "Enable/Disable debug", nil);

enum {
	/* can only execute specified commandline */
	CMD_MODE,
	/* can execute commandline like a shell */
	SHELL_MODE
};

#if SHELL_MODE
void func_mode_shell(void)
{
	vty_mode = SHELL_MODE;
}

void func_mode_cmd(void)
{
	vty_mode = CMD_MODE;
}

CMD_NODE(mode_shell, none, none, "shell", "Enable shell mode", func_mode_shell);
CMD_NODE(mode_cmd, none, &cmd_var(mode_shell), "cmd", "Enable/Disable debug vty", func_mode_cmd);
CMD_NODE(root_mode, &cmd_var(mode_cmd), none, "mode", "Select a cmdline mode", nil);
#endif

/* build root cmd list */
typedef struct cmd_root_ {
	cmd_node_st *cmd;
	struct cmd_root_ *next;
} cmd_root_st;


#if SHELL_MODE
cmd_root_st root_next9 = { &cmd_var(root_mode), NULL};
cmd_root_st root_next8 = { &cmd_var(root_debug), &root_next9};
#else
cmd_root_st root_next9 = { &cmd_var(root_jia), NULL};
cmd_root_st root_next8 = { &cmd_var(root_debug), &root_next9};
#endif
cmd_root_st root_next7 = { &cmd_var(root_exec_user_cmd), &root_next8};
cmd_root_st root_next6 = { &cmd_var(root_add_user_cmd), &root_next7};
cmd_root_st root_next5 = { &cmd_var(root_clear), &root_next6};
cmd_root_st root_next4 = { &cmd_var(root_prompt), &root_next5};
cmd_root_st root_next3 = { &cmd_var(root_quit), &root_next4};
cmd_root_st root_next2 = { &cmd_var(root_exit), &root_next3};
cmd_root_st root_next1 = { &cmd_var(root_rua), &root_next2};
cmd_root_st root_all = { &cmd_var(root_show), &root_next1};

/*
system> s c
show
├──── cmd-tree
├──── sslproxy
│     ├───── exempt-ip
│     └───── state
├──── vrrp
│     └───── brief
└──── dhcp
      ├───── client
      ├───── server
      ├───── relay1
      └───── relay2
rua
├─── clean
├─── mkinfo
├─── version
└─── help
exit
*/

#if WIN
#define UGLY_CHAR 1
#else
#define UGLY_CHAR 0
#endif

static void show_cmd_tree_child(cmd_node_st *node, int space_num, int dash_len, int show_first_l)
{
	if (nil == node) {
		return;
	}

	int show_first_l2 = 0;
	cmd_node_st *tmp = node;
	while (nil != tmp) {
		if (show_first_l) {
#if UGLY_CHAR
			cmd_printf("|");
#else
			cmd_printf("│");
#endif
		} else {
			cmd_printf(" ");
		}
		for (int i = 0; i < space_num; ++i) {
			cmd_printf(" ");
		}
		/* ├── or └── */
		/* if is the end element in cur level */
		if (nil == tmp->sibling) {
#if UGLY_CHAR
			cmd_printf("|-");
#else
			cmd_printf("└");
#endif
			show_first_l2 = 0;
		} else {
#if UGLY_CHAR
			cmd_printf("|-");
#else
			cmd_printf("├");
#endif

			show_first_l2 = 1;
		}
		for (int i = 0; i < dash_len; ++i) {
#if UGLY_CHAR
			cmd_printf("-");
#else
			cmd_printf("─");
#endif

		}
		cmd_printf(" ");

		if (tmp->type == NODE_TYPE_KW) {
			cmd_printf("%s\n", tmp->keyword);
		} else if (tmp->type == NODE_TYPE_STRING) {
			cmd_printf("<WORD>\n");
		}
		show_cmd_tree_child(tmp->head_child, space_num + strlen(tmp->keyword) + 1, dash_len, show_first_l2);
		tmp = tmp->sibling;
	}
}

static void show_cmd_tree_for_one_root(cmd_root_st *one_root)
{
	int show_first_l = 0;
	cmd_node_st *root_node = one_root->cmd;

	cmd_printf(Blue "%s\n" None, root_node->keyword);
	cmd_node_st *child = root_node->head_child;
	while (nil != child) {
		/* ├── or └── */
		/* if is the end element in cur level */
		if (nil == child->sibling) {
#if UGLY_CHAR
			cmd_printf("|-");
#else
			cmd_printf("└");
#endif
			show_first_l = 0;
		} else {
#if UGLY_CHAR
			cmd_printf("|-");
#else
			cmd_printf("├");
#endif

			show_first_l = 1;
		}
		for (int i = 0; i < strlen(root_node->keyword); ++i) {
#if UGLY_CHAR
			cmd_printf("-");
#else
			cmd_printf("─");
#endif

		}
		cmd_printf(" ");

		if (child->type == NODE_TYPE_KW) {
			cmd_printf("%s\n", child->keyword);
		} else if (child->type == NODE_TYPE_STRING) {
			cmd_printf("<WORD>\n");
		}
		show_cmd_tree_child(child->head_child,
			strlen(root_node->keyword) + 1,
			strlen(child->keyword),
			show_first_l);

		/* do for all siblings */
		child = child->sibling;
	}
}

static void show_cmd_tree(void)
{
	cmd_root_st *root_tmp = &root_all;
	while (nil != root_tmp) {
		show_cmd_tree_for_one_root(root_tmp);
		root_tmp = root_tmp->next;
	}
}


#define MAX_COMPLETE_NUM 16

/* cmd_node_st *cmd_complete(cmd_root_st *root, const char *cmd_line) */
cmd_node_st *cmd_complete(cmd_root_st *root, char *cmd_line)
{
	if (!root || !cmd_line || strlen(cmd_line) == 0) {
		zlog_cmd("root or cmdline nil, or len 0\n");
		return NULL;
	}

	char *tokens[MAX_TOKENS] = {0};
	int token_count = split_line(cmd_line, tokens, MAX_TOKENS);
	if (token_count == 0) {
		zlog_cmd("no any token\n");
		return NULL;
	}

	/* show all sibling and self cmd_nodes when meet a space int the end, such as [show ]. */
	int b_show_all_sib = 0;
	if (vty_buffer[vty_cur_pos - 1] == ' ') {
		zlog_cmd(Green "tab all completeions when meet a space?\n" None);
		b_show_all_sib = 1;
	}

	/* traverse root list and find matched root cmds */
	cmd_root_st *root_tmp = root;
	cmd_root_st *last_matched_root = nil;
	int matched_root_count = 0;
	const cmd_root_st *matched_root_list[MAX_COMPLETE_NUM] = {0};
	int first_token_len = strlen(tokens[0]);
	while (NULL != root_tmp) {
		if (0 == strncmp(root_tmp->cmd->keyword, tokens[0], first_token_len)) {
			/* match one root cmd */
			++matched_root_count;
			last_matched_root = root_tmp;
			if (matched_root_count > MAX_COMPLETE_NUM) {
				cmd_printf(Red "Error: root completion list capacity is %d now, not support more\n", MAX_COMPLETE_NUM);
				return NULL;
			} else {
				matched_root_list[matched_root_count - 1] = root_tmp;
			}

		}
		root_tmp = root_tmp->next;
	}
	if (0 == matched_root_count) {
		zlog_cmd("not find a root cmd in root all list\n");
		return NULL;
	} else if (matched_root_count > 1) {
		zlog_cmd("matched %d root cmds\n", matched_root_count);
		cmd_printf("\nmatched %d root cmds\n", matched_root_count);
		/* if not the last token, can not tab any completion */
		if (1 != token_count) {
			zlog_cmd(" root but not the last token, but match more than 1, not do auto-complete\n");
			return NULL;
		}

		for (int k = 0; k < matched_root_count; ++k) {
			/* left assign and pad with space */
			cmd_printf(Blue "  %-20s %s\n" None, matched_root_list[k]->cmd->keyword, matched_root_list[k]->cmd->desc);
		}
		/* print prompt and cmd_line again */
		prompt();
		cmd_redraw_cmdline();
		return NULL;
	}

	cmd_node_st *tmp = last_matched_root->cmd;
	int match_count = 0;
	cmd_node_st *last_matched_node = nil;
	int i = 0;
	for (; i < token_count; i++) {
		/* match cur level, node and all sibling nodes */
		while (NULL != tmp) {
			/* reset match_count and last_matched_node */
			match_count = 0;
			last_matched_node = nil;

			cmd_node_st *sib = tmp;
			const cmd_node_st *complete_list[MAX_COMPLETE_NUM] = {0};
			while (NULL != sib) {
				/* for type keyword */
				if (sib->type == NODE_TYPE_KW && sib->keyword == strcasestr(sib->keyword, tokens[i])) {
					zlog_cmd(" [token <%s> partial match one cmd_node <%s>]\n", tokens[i], sib->keyword);
					++match_count;
					/* set the last matched one */
					last_matched_node = sib;

					if (match_count > MAX_COMPLETE_NUM) {
						cmd_printf(Red "Error: completion list capacity is 16 now, not support more\n");
						/* Todo: show the completion list if more than the capacity */
						exit(-1);
					} else {
						complete_list[match_count - 1] = last_matched_node;
					}
				} else if (sib->type == NODE_TYPE_STRING) {
					zlog_cmd("for cmd node type string\n");
					todo("Store the input string in vty_try_execute, and modify vty_try_execute");

					/* Todo: node string not support has siblings now, maybe support it inthe future */
					/* not tab show any thing here */
					++match_count;
					last_matched_node = sib;
					break;
#if 0
					++match_count;
					/* set the last matched one */
					last_matched_node = sib;
					if (match_count > 16) {
						cmd_printf(Red "Error: completion list capacity is 16 now, not support more\n");
						/* Todo: show the completion list if more than the capacity */
						exit(-1);
					} else {
						complete_list[match_count - 1] = last_matched_node;
					}
#endif
				}
				sib = sib->sibling;
			}

			zlog_cmd("    cur match_count %d\n", match_count);

			/* if not match */
			if (0 == match_count) {
				zlog_cmd("  token <%s> not match any cur level cmd node\n", tokens[i]);
				return NULL;
			} else if (1 == match_count) { /* match only one, return the matched node */
				/* if is the last token, tab the only one completion */
				if (i == token_count - 1) {
					zlog_cmd("  OK:  Match all nodes, eol node <%s>\n", last_matched_node->keyword);
					tmp = last_matched_node;
					goto tab_complete_one;
				} else {
					/* If not the last token, and cur token match one cmd node,
					 * Should continue to match the next level.
					 */
					goto next_level;
				}
			} else { /* match more than 1 */
				/* if not the last token, can not tab any completion */
				if (i != token_count - 1) {
					zlog_cmd(" not the last token, but match more than 1, not do auto-complete\n");
					return NULL;
				}

				/* if is the last token, should list all the completions */
				cmd_printf("\n");
				for (int k = 0; k < match_count; ++k) {
					/* left assign and pad with space */
					cmd_printf(Blue "  %-20s %s\n" None, complete_list[k]->keyword, complete_list[k]->desc);
				}
				/* print prompt and cmd_line again */
				prompt();
				cmd_redraw_cmdline();
				/* match more than one, return null (not do auto-complete) */
				return NULL;
			}
		}

next_level:
		/* next tree level */
		tmp = last_matched_node->head_child;
	}

	return nil;

tab_complete_one:
	if (!b_show_all_sib) {
		return last_matched_node;
	} else {
		// TODO: if option lists has a whole-matched node, just return and do nothing
		// TODO: get the longest comman prefix and complete to there
		cmd_printf("\n");
		if (tmp->func != NULL) {
			cmd_printf(Blue "  <cr>\n");
		}
		cmd_node_st *child = tmp->head_child;
		if (NULL != child) {
			/* print all completion options */
			do {
				if (child->type == NODE_TYPE_KW) {
					/* left assign and pad with space */
					cmd_printf(Blue "  %-20s %s\n" None, child->keyword, child->desc);
				} else if (child->type == NODE_TYPE_STRING) {
					cmd_printf(Blue "  %-20s %s\n" None, "WORD(length: 1-16)", child->desc);
				}

				child = child->sibling;
			} while (NULL != child);
		}
		/* print prompt and cmd_line again */
		prompt();
		cmd_redraw_cmdline();
		/* don't do auto-complete, just print all completion options */
		return NULL;
	}
}


/* return the start pos for the k-th token in vty_buffer.
 * token_num is cmdline's token count
 */
static int find_token_k_start_pos(int token_num, int k)
{
	if (k < 0 || k > token_num) {
		return -1;
	}

	int token_cnt = 0; /* cur found token count */
	int i = 0; /* for traver vty_buffer */
	int start_pos = 0;

	while (i < vty_used_len) {
		/* skip prefix space */
		while (' ' == vty_buffer[i]) {
			++i;
		}

		/* if meet the end? */
		if (i == vty_used_len) {
			break;
		}

		/* record cur token pos */
		start_pos = i;

		/* find cur token end pos */
		while (vty_buffer[i] != ' ' && vty_used_len != i) {
			++i;
		}

		++token_cnt;

		if (k == token_cnt) {
			return start_pos;
		}
	}
	return -1;
}

cmd_node_st *cmd_try_lookup(cmd_root_st *root, char *cmd_line) {
	if (!root || !cmd_line || strlen(cmd_line) == 0) {
		zlog_cmd("root or cmdline nil, or len 0\n");
		return NULL;
	}

#if 0
	/* reset it every time in */
	memset(cmd_parser_string_array, 0, 32);
#endif

	char *tokens[MAX_TOKENS] = {0};
	int token_count = split_line(cmd_line, tokens, MAX_TOKENS);
	if (token_count == 0) {
		zlog_cmd("no any token\n");
		return NULL;
	}

	/* traverse root list and find a matcher root cmd */
	cmd_root_st *root_tmp = root;
	int match_root_cnt = 0;
	cmd_node_st *matched_root_node = nil;
	while (NULL != root_tmp) {
		/* match prefix */
		if (root_tmp->cmd->keyword == strcasestr(root_tmp->cmd->keyword, tokens[0])) {
			matched_root_node = root_tmp->cmd;
			match_root_cnt++;
		}
		root_tmp = root_tmp->next;
	}
	if (match_root_cnt > 1) {
		zlog_cmd("match %d root, ambiguous!\n", match_root_cnt);
		cmd_printf("%*s", get_prompt_len() + find_token_k_start_pos(token_count, 1), "");
		cmd_printf( Red "^-----ambiguous keyword %s\n" None, tokens[0]);
		return NULL;
	}

	if (nil == matched_root_node) { /* or match_root_cnt is 0 */
		zlog_cmd("not find a root cmd in root all list\n");
		for (int i = 0; i < get_prompt_len(); ++i) {
			cmd_printf(" ");
		}
		for (int i = 0; i < vty_used_len; ++i) {
			if (vty_buffer[i] == ' ') {
				cmd_printf(" ");
			} else {
				break;
			}
		}
		cmd_printf( Red "^-----unrecognized keyword %s\n" None, tokens[0]);
		return NULL;
	}

	cmd_node_st *tmp = matched_root_node;
	int i = 0;
	int match_tmp_count = 0; /* how many cmd node can tokens[i] match in this level (match prefix) */
	cmd_node_st *match_tmp_node = nil;
	for (; i < token_count; i++) {
		/* match cur level, self node and all sibling nodes */
		match_tmp_count = 0;
		match_tmp_node = nil;
		while (NULL != tmp) {
			if (tmp->type == NODE_TYPE_KW) {
				if (tmp->keyword == strcasestr(tmp->keyword, tokens[i])) {
					match_tmp_count++;
					match_tmp_node = tmp;
					/* match, and search the next sibling to see see how many cmd nodes can be matched (match prefix) */
					zlog_cmd("  match cur token <%s>, continue match sibling cmd node in current level\n",
							tokens[i]);
				} else {
					/* not match, search the next sibling */
					zlog_cmd("  not match token <%s> with sibling <%s>, go match this next "
							"sibling\n",
							tokens[i], tmp->keyword);
				}
				tmp = tmp->sibling;
				continue;
			} else if (tmp->type == NODE_TYPE_STRING) {
				match_tmp_count++;
				match_tmp_node = tmp;

				/* Store this token to cmd context, which will be used for cmd callback */
				if (nil != cmd_parser_string_array[tmp->str_idx]) {
					free(cmd_parser_string_array[tmp->str_idx]);
				}
				cmd_parser_string_array[tmp->str_idx] = malloc(strlen(tokens[i]) + 1);
				strcpy(cmd_parser_string_array[tmp->str_idx], tokens[i]);

				/* string not support has sibling now */
				break;
			}
		}

		if (0 == match_tmp_count) {
			/* tokens[i] not match any cur level cmd node */
			zlog_cmd("  token<%s> not match any cur level cmd node\n", tokens[i]);
			int unfind_token_start_pos = 0;

			/*
			 * tokens[i] not match cmd node, try to find the pos for token[i] in cmdline.
			 * this pos is used to locate the `^` position.
			 */
			unfind_token_start_pos = find_token_k_start_pos(token_count, i + 1);
#if 0
			for (int j = 0; j < prompt_len + unfind_token_start_pos; ++j) {
				cmd_printf(" ");
			}
#else
			/* write <n> spaces: printf("%*s", n, ""); */
			cmd_printf("%*s", get_prompt_len() + unfind_token_start_pos, "");
#endif
			cmd_printf( Red "^-----unrecognized keyword %s\n" None, tokens[i]);
			return NULL;
		} else if (1 != match_tmp_count) {
			/* match many cmd node, ambiguous */
			int ambiguous_token_pos = 0;

			ambiguous_token_pos = find_token_k_start_pos(token_count, i + 1);

			/* write <n> spaces: printf("%*s", n, ""); */
			cmd_printf("%*s", get_prompt_len() + ambiguous_token_pos, "");
			cmd_printf( Red "^-----ambiguous keyword %s\n" None, tokens[i]);
			/*
			 * Todo: tab need to complete more char when match more than one,
			 * such as 'show dhcp r' can tab "relay" when "show dhcp [ relay1 | relay2]"
			 */
			return NULL;
		} else { /* match_tmp_count is 1 */
			/* match only one, good, goto next level */
			zlog_cmd("  curl cmd tree level %d match only one cmd node, good, goto next level\n", i);
			tmp = match_tmp_node->head_child;
		}
	}

	/* now match_tmp_count Must be one, because we did it */
	if (1 == match_tmp_count) {
		zlog_cmd("  OK:  Match all nodes, eol node <%s>\n", match_tmp_node->keyword);
		return match_tmp_node;
	} else {
		cmd_printf(Red " Fatal error: should not be here!!!\n BAD: not match all nodes\n");
		return nil;
	}
}



/* one line max char count */
#define VTY_BUF_MAX_LEN (1024)

/* vty relevant global variables */
int vty_used_len = 0; /* record current cmdline's length */
int vty_cur_pos = 0; /* record current cmdline's cursor position */
uchar vty_buffer[VTY_BUF_MAX_LEN] = { 0 }; /*  cmdline buffer */

#if !WIN
struct termios def_term;
#endif

/* let compiler to check the format string */
#define PRINT_FORMAT(a, b) __attribute__((format(printf, a, b)))
void cmd_printf(const char *fmt, ...) PRINT_FORMAT(1, 2);
void cmd_printf(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vprintf(fmt, ap);
	va_end(ap);
	return;
}


#if WIN
/* for Windows */
void enable_raw_mode(void)
{
	HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);
	DWORD mode;

	/* Get the mode of the current console */
	GetConsoleMode(hStdin, &mode);
	/* Close the echo and handle the input */
	mode &= ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT);
	SetConsoleMode(hStdin, mode);
}

#else
/* for Linux */
void disable_raw_mode(void)
{
	int r = tcsetattr(STDIN_FILENO, TCSAFLUSH, &def_term);
	if (-1 == r) {
		die("tcsetattr in disable Raw Mode");
	}
}

void enable_raw_mode(void)
{
	static bool got_def_term = false; /* whether we have got default termios settings */
	struct termios raw;

	/* store the default terminal settings */
	if (false == got_def_term) {
		if (-1 == tcgetattr(STDIN_FILENO, &def_term)) {
			die("tcgetattr");
		}
		got_def_term = true;
		atexit(disable_raw_mode);
	}

	raw = def_term;
	/*
	 * ECHO: Disable echo
	 * ICANON: Read one by one instead of by one line
	 * ISIG: Close signal: Ctrl-c, Ctrl-z
	 */
	raw.c_lflag &= ~(ECHO | ICANON | ISIG);

	/*
	 * VMIN set the min input char count for the return of function read.
	 * Here set it as 0, so if there is any input need be read, read will return immediately.
	 *
	 * VTIME set the max wait time for waiting read() return.
	 * It's unit is 1/10 second.
	 * If read time out, it will return 0.
	 * It's meaningful, because its return value is the char counts we read.
	 * */
	raw.c_cc[VMIN] = 0;
	raw.c_cc[VTIME] = 1; /* read will wait for 1/10 seconds */

	if (-1 == tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw)) {
		die("tcsetattr in Enable Raw Mode");
	}
}
#endif


bool set_block(int fd) {
#if !WIN
	int flags = fcntl(fd, F_GETFL);
	if (flags == -1) {
		printf("fcntl(F_GETFL) failed for fd %d: %s\n", fd, strerror(errno));
		return false;
	}

	flags &= (~O_NONBLOCK);
	if (fcntl(fd, F_SETFL, flags) == -1) {
		printf("fcntl(F_SETFL) failed for fd %d: %s\n", fd, strerror(errno));
		return false;
	}
#endif
	return true;
}

void stdio_set_block(void)
{
	if (!set_block(STDIN_FILENO)) {
		printf("Failed to set STDIN_FILENO to blocking mode\n");
	}

	if (!set_block(STDOUT_FILENO)) {
		printf("Failed to set STDOUT_FILENO to blocking mode\n");
	}

	return;
}

void close_stdout_line_buffer(void)
{
	zlog_vty("Close stdout line buffer, so we can see the print immediately\n");
	setbuf(stdout, NULL);
}

void init_stdio(void)
{
	stdio_set_block();
	close_stdout_line_buffer();
}

void welcome(void)
{
	cmd_printf(Cyan);
	cmd_printf("##########################\n");
	cmd_printf("##                      ##\n");
	cmd_printf("## Z Cli -- version 1.0 ##\n");
	cmd_printf("##                      ##\n");
	cmd_printf("##########################\n\n");
	cmd_printf(None);
}

#define P_COLOR_G 0
#define P_COLOR_R 1
#define P_COLOR_B 2
#define P_COLOR_Y 3

char *vty_prompt = nil;
int vty_prompt_color = 0;

void init_prompt(void)
{
	const char *default_prompt = "system> ";
	const int len = strlen(default_prompt);

	vty_prompt = (char *)malloc(len + 1);
	if (nil == vty_prompt) {
		cmd_printf(Red "malloc for prmpy failed\n" None);
		exit(-1);
	}
	memcpy(vty_prompt, default_prompt, len);
	vty_prompt[len] = '\0';
}

void cmd_mode_prompt(void)
{
	switch (vty_prompt_color) {
	case P_COLOR_G:
		cmd_printf(Green);
		break;
	case P_COLOR_R:
		cmd_printf(Red);
		break;
	case P_COLOR_B:
		cmd_printf(Blue);
		break;
	case P_COLOR_Y:
		cmd_printf(Yellow);
		break;
	default:
		/* cmd_printf(White); */
		break;
	}
	cmd_printf("%s", vty_prompt);
	cmd_printf(None);
}

#if SHELL_MODE
void shell_mode_prompt(void)
{
	cmd_printf(Red "(shell_mode)# " None);
}
#endif

void prompt(void)
{
#if SHELL_MODE
	if (vty_mode == CMD_MODE) {
		cmd_mode_prompt();
		return;
	}
	shell_mode_prompt();
#else
	cmd_mode_prompt();
#endif
}

void set_prompt(const char *s)
{
	if (nil == s) {
		cmd_printf("Null prompt error\n");
		return;
	}

	if (vty_prompt) {
		free(vty_prompt);
	}

	int len = strlen(s);
	vty_prompt = (char *)malloc(len + 3); /* 1 for '\0', 2 for [> ] */
	if (nil == vty_prompt) {
		cmd_printf(Red "malloc prompt error\n" None);
		return;
	}
	memcpy(vty_prompt, s, len);
	vty_prompt[len] = '>';
	vty_prompt[len + 1] = ' ';
	vty_prompt[len + 2] = '\0';
}

int get_prompt_len(void)
{
#if SHELL_MODE
	if (vty_mode == CMD_MODE) {
		return strlen(vty_prompt);
	} else {
		return strlen("(shell_mode)# ");
	}
#else
	return strlen(vty_prompt);
#endif
}



#if SHELL_MODE
int vty_mode = CMD_MODE;

void set_mode(int mode)
{
	if (mode > SHELL_MODE) {
		cmd_printf(Red "Bad mode\n");
		return;
	}

	if (vty_mode == mode) {
		return;
	}

	vty_mode = mode;
	if (mode == CMD_MODE) {
		enable_raw_mode();
	} else {
		disable_raw_mode();
	}
}

int get_mode(void)
{
	return vty_mode;
}
#endif

/* key assic code value */
#if 0
#define CMD_KEY_ARROW1	'\033' /* Escape character: '\033' */
#else
#define CMD_KEY_ESCAPE	'\033'
#endif
#define CMD_KEY_ARROW2	'[' /* CSI: Control Sequence Identifier */
#define CMD_KEY_ARROW3	'3'
#define CMD_KEY_UP		'A'  /* '\033', '[', 'A' */
#define CMD_KEY_DOWN 	'B'  /* '\033', '[', 'B' */
#define CMD_KEY_RIGHT 	'C'  /* '\033', '[', 'C' */
#define CMD_KEY_LEFT 	'D'  /* '\033', '[', 'D' */

#define CMD_KEY_HOME	'H' /* 27 91 72, same func with ctrl-a */
#define CMD_KEY_END		'F' /* 27 91 70, same func with ctrl-e */

#if 0
#define CMD_KEY_ALT_B	'b'  /* alt-b: 27 98 */
#define CMD_KEY_ALT_F	'f' /* alt-f: 27 102 */
#define CMD_KEY_ALT_Z	'z' /* alt-z: 27 122 */
#define CMD_KEY_ALT_X	'x' /* alt-x: 27 120 */
#endif

#define CMD_KEY_DELETE		'~'   /* 27 91 51 126: "\033 [ 3 ~" */
#define CMD_KEY_BACKSPACE	127
#define CMD_KEY_CTRL_H	8


/*
 * refered to: ttydefaults.h
 * ctrl-w: Uppercase character's ASICC code - '@'
 * such as: ctrl-w, 'W' - '@'
 */
#ifndef CTRL
# define CTRL(c) (c & 0x1F) /* -64, means bit 6 => 0, bit 5 is 0 for uppercase char */
/* # define CTRL(c) (c - '@') */
#endif

#define CMD_KEY_CTRL_W	CTRL('W')
#define CMD_KEY_CTRL_U	CTRL('U') /* zxqin add: kill line */
#define CMD_KEY_CTRL_E	CTRL('E')
#define CMD_KEY_CTRL_A	CTRL('A')
#define CMD_KEY_CTRL_L	CTRL('L') /* zxqin add(left) : move cur pos to the last word */
#define CMD_KEY_CTRL_R	CTRL('R') /* zxqin add(right): move cur pos to the next word */
#define CMD_KEY_CR		13  /* '\r' */
#define CMD_KEY_LF		10  /* '\n' */
#define CMD_KEY_TAB		9   /* zxqin: ascii is equal to ctrl-i */
#define CMD_KEY_QUERY	'?' /* '?'  */
#define CMD_KEY_SPACE	' '
#define CMD_KEY_BACKSPACE_VTY	8

void cmd_put_one(uchar c)
{
	cmd_printf("%c", c);
}

/* move cursor one step back */
void cmd_back_one(void)
{
	cmd_printf("\b");
}

bool is_all_space_after_cursor(void)
{
	for (int i = vty_cur_pos; i < vty_used_len; ++i) {
		if (!isspace(vty_buffer[i])) {
			return false;
		}
	}
	return true;
}

void cmd_redraw_cmdline(void)
{
	vty_cur_pos = 0;
	for (int i = 0; i < vty_used_len; ++i) {
		write(1, &vty_buffer[vty_cur_pos], 1);
		vty_cur_pos++;
	}
	vty_cur_pos = vty_used_len;
}


int get_last_token_start_and_end_pos_from_cmdline(int *last_token_pos, int *last_token_end_pos, const char *cmdline)
{
	const int cmd_len = vty_used_len + 1;
	for (int i = cmd_len - 1; i >= 0; --i) {
		if (*last_token_end_pos == 0) {
			if (cmdline[i] != ' ') {
				/* record the end pos for last token */
				*last_token_end_pos = i;
				zlog_cmd("  record end pos as %d\n", i);
			} else {
				/* ignore space, continue */
			}
		} else {
			/* last_token_end_pos has met, now move until meet '\0' or pos 0 */
			if (cmdline[i] == ' ') {
				*last_token_pos = i + 1;
				zlog_cmd("  record start pos as %d\n", i + 1);
				break;
			} else {
				/* move forward until met the first space */
			}
		}
	}
	zlog_cmd(Green "last_token_pos=%d, last_token_end_pos=%d\n" None, *last_token_pos, *last_token_end_pos);

	return 0;;
}

void vty_try_complete(void)
{
	char *cmdline = NULL;
	int last_token_pos = 0;
	int last_token_end_pos = 0;
	int last_token_len = 0;

	if (is_cmdline_empty()) {
		zlog_cmd("vty_used_len 0, tab all root cmd nodes\n");
		/* tab show all root cmds */
		cmd_printf("\n");
		cmd_root_st *root_tmp = &root_all;
		while (NULL != root_tmp) {
			/* left assign and pad with space */
			cmd_printf(Blue"  %-20s %s\n" None, root_tmp->cmd->keyword, root_tmp->cmd->desc);
			root_tmp = root_tmp->next;
		}
		prompt();
#if 0
		/* Little Bug here, should be a better way */
		/* write <n> spaces: printf("%*s", n, ""); */
		cmd_printf("%*s", vty_used_len /* vty_cur_pos */, "");
#else
		cmd_redraw_cmdline();
#endif
		return;
	}

	cmdline = malloc(vty_used_len + 1);
	if (NULL == cmdline) {
		zlog_cmd("%s: malloc error, %s\n", __func__, strerror(errno));
		goto end; /* free null is ok, see `man free` for detail */
	}
	memcpy(cmdline, vty_buffer, vty_used_len);
	cmdline[vty_used_len] = '\0';

	cmd_node_st *res = cmd_complete(&root_all, cmdline);
	if (NULL == res) {
		zlog_cmd(" [compelete] Not find cmd node for cmdline<%s>\n", cmdline);
		free(cmdline);
		return;
	} else {
		/* match a string node, do not tab complete */
		if (res->type == NODE_TYPE_STRING) {
			zlog_cmd("match a string node, do not tab complete\n");
			free(cmdline);
			return;
		}
		/* get the last token len, for print 'unrecognized keyword' in the right position */
		get_last_token_start_and_end_pos_from_cmdline(&last_token_pos, &last_token_end_pos, (const char*)vty_buffer);
		if (last_token_end_pos - last_token_pos == 0) {
			zlog_cmd(" no last token\n");
			goto end;
		}
		last_token_len = last_token_end_pos - last_token_pos + 1;
		const int kw_len = strlen(res->keyword);
		for (int i = last_token_len - 1; i < kw_len; ++i) {
			cmd_handle_insert(res->keyword[i]);
		}
		cmd_handle_insert(' '); /* add a space */
	}

end:
	free(cmdline);
}

void cmd_handle_tab(void)
{
	zlog_cmd("\n%s\n", __func__);
	if (is_comments_line()) {
		zlog_cmd("comments line, do not try complete\n");
		return;
	}

	if (is_all_space_after_cursor()) {
		zlog_cmd("\nYes: all space is after cursor\n");
		vty_try_complete();
	} else {
		zlog_cmd("\nNo: not all space is after cursor\n");
#if 1
		/*
		 * From nhe's idea:
		 * If cursor not in the end and no space right, clear the right part, and do auto-complete
		 */
		while (vty_cur_pos < vty_used_len) {
			cmd_handle_delete();
		}
		vty_try_complete();
#endif
		return;
	}
}

bool all_vty_buffer_is_space(void)
{
	int i = 0;
	for (i = 0; i < vty_used_len; i++) {
		if (vty_buffer[i] != ' ') {
			return false;
		}
	}
	return true;
}

bool is_cmdline_empty(void)
{
	if (vty_used_len <= 0 || all_vty_buffer_is_space()) {
		return true;
	}
	return false;
}

bool is_comments_line(void)
{
	for (int i = 0; i < vty_used_len; i++) {
		if (isspace(vty_buffer[i])) {
			continue;
		} else {
			/* Check the first non-space char is # */
			if ('#' == vty_buffer[i]) {
				return true;
			} else {
				return false;
			}
		}
	}

	/* empty line, all buffer is whitespace */
	return false;
}

void vty_add_history(void)
{
	int old_idx = cmd_history_insert_pos - 1;

	if (old_idx >= 0 && old_idx < MAX_HISTORY && cmd_history_array[old_idx] != nil
		&& 0 == strcmp((const char *)vty_buffer, cmd_history_array[old_idx])) {
		/* && 0 == strncmp((const char *)vty_buffer, cmd_history_array[old_idx], strlen(cmd_history_array[old_idx]))) { */
		cmd_history_cur_pos = cmd_history_insert_pos;
		return;
	}

	/* scroll off the hisrory array if match the max number */
	if (cmd_history_insert_pos >= MAX_HISTORY) {
		free(cmd_history_array[0]);

		for (int i = 0; i < MAX_HISTORY - 1; ++i) {
			cmd_history_array[i] = cmd_history_array[i + 1];
		}
		cmd_history_insert_pos = MAX_HISTORY - 1;
		cmd_history_array[cmd_history_insert_pos] = nil;
	}

	if (cmd_history_array[cmd_history_insert_pos]) {
		free(cmd_history_array[cmd_history_insert_pos]);
		cmd_history_array[cmd_history_insert_pos] = nil;
	}
#if 0
	vty_buffer[vty_used_len] = '\0'; /* Warn: modify vty_buffer for strdup */
#endif
	cmd_history_array[cmd_history_insert_pos] = strdup((const char *)vty_buffer);
	++cmd_history_insert_pos;
	cmd_history_cur_pos = cmd_history_insert_pos;

	zlog_cmd(Blue "insert history <%s>\n", cmd_history_array[cmd_history_insert_pos - 1]);
}

void cmd_handle_enter(void)
{
	cmd_printf("\n");

	if (is_cmdline_empty()) {
		goto prompt;
	}
	if (is_comments_line()) {
		goto add_hist;
	}
	zlog_cmd("try to execute cmdline: %s\n", vty_buffer);

	/* cmd tree */
	{
		char *cmdline = NULL;
		if (0 == vty_used_len) {
			zlog_cmd("%s: vty_used_len 0, return\n", __func__);
			goto prompt;
		}
		cmdline = malloc(vty_used_len + 1);
		if (NULL == cmdline) {
			zlog_cmd("%s: malloc error, %s\n", __func__, strerror(errno));
			goto add_hist;
		}
		cmdline[vty_used_len] = '\0';
		memcpy(cmdline, vty_buffer, vty_used_len);

		cmd_node_st *res = cmd_try_lookup(&root_all, cmdline);
		if (NULL == res) {
			zlog_cmd("Not find cmd node for cmdline<%s>\n", cmdline);
			free(cmdline);
			goto add_hist;
		}
		if (NULL == res->func) {
			zlog_cmd("cmd node <%s> has no callback func\n", res->keyword);
			/* move ^ to a right pos */
			/* write <n> spaces: printf("%*s", n, ""); */
			cmd_printf("%*s", vty_used_len + get_prompt_len(), "");
			cmd_printf(Red "^-----incomplete command\n" None);
			free(cmdline);
			goto add_hist;
		}
		/* execute cmd_node callback func */
		res->func();

		free(cmdline);
		cmdline = NULL;
	}

add_hist:
	if (!is_cmdline_empty()) {
		vty_add_history();
	}

prompt:
	/* after execute cmd, reset vty buffer and cur pos len, used len */
	memset(vty_buffer, 0, VTY_BUF_MAX_LEN);
	vty_used_len = 0;
	vty_cur_pos = 0;

	prompt();
}

void cmd_handle_query(void)
{
	todo("1. complete when in the word");
	todo("2. complete when cur pos is space");
#if 1
	/* if input '?', try to look up matched and available cmd, and auto complete the cmd node */
	cmd_printf("?");
#else
	cmd_handle_insert('?');
#endif
}

static inline void cmd_print_history(void)
{
	/* clear line */
	cmd_handle_to_line_end();
	cmd_handle_kill_line();

	/* draw history line */
	int len = strlen(cmd_history_array[cmd_history_cur_pos]);
	memcpy(vty_buffer, cmd_history_array[cmd_history_cur_pos], len);
	vty_cur_pos = 0;
	vty_used_len = len;
	cmd_redraw_cmdline();
}


void switch_to_prev_cmdline(void)
{
	if (cmd_history_cur_pos - 1 < 0) {
		return;
	}
	if (nil == cmd_history_array[cmd_history_cur_pos - 1]) {
		return;
	}

	--cmd_history_cur_pos;

	cmd_print_history();
}

void switch_to_next_cmdline(void)
{
	if (cmd_history_cur_pos >= cmd_history_insert_pos) {
		return;
	}

	++cmd_history_cur_pos;

	/* cmd_history_cur_pos += 1; */
	if (cmd_history_cur_pos > MAX_HISTORY - 1
		|| nil == cmd_history_array[cmd_history_cur_pos]) {
		/* clear line */
		cmd_handle_to_line_end();
		cmd_handle_kill_line();
	} else {
		/* cmdline switch to the next history */
		cmd_print_history();
	}
}


void cmd_handle_up(void)
{
	switch_to_prev_cmdline();
}

void cmd_handle_down(void)
{
	switch_to_next_cmdline();
}

void cmd_handle_left(void)
{
	if (vty_cur_pos > 0) {
		vty_cur_pos--;
		cmd_back_one();
	}
}

void cmd_handle_right(void)
{
	if (vty_cur_pos < vty_used_len) {
		cmd_put_one(vty_buffer[vty_cur_pos]);
		vty_cur_pos++;
	}
}

void cmd_handle_backspace(void)
{
	int size = vty_used_len - vty_cur_pos;
	int i = 0;

	if (vty_cur_pos <= 0) {
		return;
	}
	vty_cur_pos--;
	vty_used_len--;
	cmd_back_one();

	/* move the rest char to left */
	if (size > 0) {
		/* memcpy can not handle memory ranges overlap, use memmove instead */
		memmove(&vty_buffer[vty_cur_pos], &vty_buffer[vty_cur_pos + 1], size);
	}
	vty_buffer[vty_used_len] = '\0';

	/* print the rest char */
	for (i = 0; i < size; i++) {
		cmd_put_one(vty_buffer[vty_cur_pos + i]);
	}

	cmd_put_one(' ');

	for (i = 0; i < size + 1 ; i++) {
		cmd_back_one();
	}
}

void cmd_handle_delete(void)
{
	if (vty_cur_pos < vty_used_len) {
		cmd_handle_right();
		cmd_handle_backspace();
	}
}

void cmd_handle_kill_line(void)
{
	while (vty_cur_pos > 0) {
		cmd_handle_backspace();
	}
}

void cmd_handle_clear_screen(void)
{
#if 0
	cmd_printf("\033[H\033[J");
#else
	/* see man clear, for details of E3 extension in which we can clear the scrollback buffer  */

	/* This prints the clear screen and move cursor to top-left corner control
    * characters for VT100 terminals. This means it will not work on
    * non-VT100 compliant terminals, namely Windows' cmd.exe, but should
    * work on anything unix-y. */
	cmd_printf("\033[H\033[2J\033[3J");
#endif
	prompt();
	vty_cur_pos = 0;
	vty_used_len = 0;
}

UNUSED void cmd_search_in_history(const char *buffer)
{
	/*
	 * show like this:
	 * 1 clear
	 * 2 show cmd-tree
	 * 3 rua help
	 * Input history id: xx
	 *
	 * When put the showing id of hist, prompt and fill vty as this history...
	 */

	int k = 0;
	for (int i = 0; i < cmd_history_cur_pos; ++i) {
		if (NULL == strstr(cmd_history_array[i], buffer)) {
			continue;
		}
		++k;
		cmd_printf("%-2d %s\n" None, k, cmd_history_array[i]);
	}
	prompt();
}

void cmd_handle_search_history(void)
{
#if !WIN
	vty_cur_pos = 0;
	vty_used_len = 0;
	cmd_redraw_cmdline();

	/* cmd_printf(Green "\nSearch in history(%d bytes at most):" None, MAX_HIST_SEARCH_CHAR_NUM); */
	cmd_printf(Yellow "\nSearch in history: " None);

#if 1
	disable_raw_mode();

	/* read one line, and search in history  */
	/* static char search_str[MAX_HIST_SEARCH_CHAR_NUM] = {0}; */

	char *buffer = NULL;
    size_t bufsize = 0;

    ssize_t characters = getline(&buffer, &bufsize, stdin);
    if (-1 == characters) {
		/* read failed or meet EOF */
		goto end;
    }
	/* last '\n' change as '\0' */
	buffer[strlen(buffer) - 1] = '\0';
	cmd_search_in_history(buffer);

end:
    free(buffer);
	enable_raw_mode();
#else
	cmd_search_in_history((char *)vty_buffer);
	memset(vty_buffer, 0, VTY_BUF_MAX_LEN);
	vty_used_len = 0;
	vty_cur_pos = 0;
#endif

#endif
}

void cmd_handle_to_line_end(void)
{
	/* move cur pos to the end of line */
	while (vty_cur_pos < vty_used_len) {
		cmd_put_one(vty_buffer[vty_cur_pos]);
		vty_cur_pos++;
	}
}

void cmd_handle_to_line_begin(void)
{
	/* move cur pos to the begin of line */
	while (vty_cur_pos > 0) {
		vty_cur_pos--;
		cmd_back_one();
	}
}

/* alt+b, alt+z */
void cmd_handle_backward_word(void)
{
	while (vty_cur_pos > 0 && vty_buffer[vty_cur_pos - 1] == ' ') {
		cmd_handle_left();
	}
	while (vty_cur_pos > 0 && vty_buffer[vty_cur_pos - 1] != ' ') {
		cmd_handle_left();
	}
}

/* alt+f, alt+x */
void cmd_handle_forward_word(void)
{
	while (vty_cur_pos != vty_used_len && vty_buffer[vty_cur_pos] != ' ') {
		cmd_handle_right();
	}
	while (vty_cur_pos != vty_used_len && vty_buffer[vty_cur_pos] == ' ') {
		cmd_handle_right();
	}
}

/* delete one word before cursor */
void cmd_handle_del_prev_word(void)
{
	while (vty_cur_pos > 0 && vty_buffer[vty_cur_pos - 1] == ' ') {
		cmd_handle_backspace();
	}
	while (vty_cur_pos > 0 && vty_buffer[vty_cur_pos - 1] != ' ') {
		cmd_handle_backspace();
	}
}

static int is_non_printable_char(int c)
{
	/*
	 * Whether a char is a control char.
	 * Control chars are non-printable cahrs, and we dont want print to sreen.
	 *
	 * ASCII codes 0-31 are all control chars, and 127 is also a control char.
	 * ASCII codes 32-126 are all printable.
	 */
	if (c <= 0) return true;
	if (c <= 31) return true;
	if (c == 127) return true;
	return false;
}

void cmd_handle_insert(int c) {
	ulong i = 0;
	ulong size = 0;

	if (is_non_printable_char(c)) {
		zlog_vty("non-printable char <%d>, do not insert it\n", c);
		return;
	}

	/* check used len < buf max len */
	if (vty_used_len >= VTY_BUF_MAX_LEN) {
		zlog_vty("cmd_handle_insert, ulUsedLen(%u)>=ulBufMaxLen(%u, ulCurrentPos=%u)",
				  vty_used_len, VTY_BUF_MAX_LEN, vty_cur_pos);
		fprintf(stderr, "Error: insert failed, reach the max cmdline buf len limit %d\n", VTY_BUF_MAX_LEN);
		return;
	}

	/* check used len < cur pos */
	if (vty_used_len < vty_cur_pos) {
		/* Should never happen */
		fprintf(stderr, "Fatal error<%s>: vty_used_len %d < vty_cur_pos %d\n", __func__, vty_used_len, vty_cur_pos);
		exit(-1);
	}

	/* pust char in cursor position, and move the rest char to right */
	size = vty_used_len - vty_cur_pos;
	if (size > 0) {
		/* memcpy can not handle memory ranges overlap, use memmove instead */
		memmove(&vty_buffer[vty_cur_pos + 1], &vty_buffer[vty_cur_pos], size);
	}
	vty_buffer[vty_cur_pos] = c;

	for (i = 0; i < size + 1; i++) {
		cmd_put_one(vty_buffer[vty_cur_pos + i]);
	}

	for (i = 0; i < size; i++) {
		cmd_back_one();
	}

	vty_cur_pos++;
	vty_used_len++;

	return;
}

enum KEY_TYPE {
	ARROW_LEFT = 1000,
	ARROW_RIGHT,
	ARROW_UP,
	ARROW_DOWN,
	DEL_KEY,
	HOME_KEY,
	END_KEY,
	PAGE_UP,
	PAGE_DOWN,
	ALT_B_KEY,
	ALT_F_KEY,
	ALT_Z_KEY,
	ALT_X_KEY,
};


#if !WIN
/* for Linux */
int cmd_read_key(void)
{
	int nread = 0;
	char c = 0;

	while ((nread = read(STDIN_FILENO, &c, 1)) != 1) {
		if (nread == -1 && errno != EAGAIN) {
			die("read");
		}
	}

	/* if not a key press sequence */
	if (CMD_KEY_ESCAPE != c) {
		return c;
	}

	/* first char: <escape> */
	char seq[3] = {0};

	/* 2-char sequence */
	/* read timeout, we think users only press <ESC> */
	if (read(STDIN_FILENO, &seq[0], 1) != 1) {
		return CMD_KEY_ESCAPE;
	}

	switch (seq[0]) {
	case 'b':
		zlog_vty("Alt-b\n");
		return ALT_B_KEY;
	case 'f':
		zlog_vty("Alt-f\n");
		return ALT_F_KEY;
	case 'z':
		zlog_vty("Alt-z\n");
		return ALT_Z_KEY;
	case 'x':
		zlog_vty("Alt-x\n");
		return ALT_X_KEY;
	default:
		break;
	}

	/* 3-char sequence */
	/* read timeout, we think users only press <ESC> */
	if (read(STDIN_FILENO, &seq[1], 1) != 1) {
		return CMD_KEY_ESCAPE;
	}

	if (seq[0] == CMD_KEY_ARROW2) {
		/*
		 * Page Up/Down
		 * Home/End
		 */
		if (seq[1] >= '0' && seq[1] <= '9') {
			/* 4-char sequence */
			/* read timeout, we think users only press <ESC> */
			if (read(STDIN_FILENO, &seq[2], 1) != 1) {
				return CMD_KEY_ESCAPE;
			}

			if (seq[2] == '~') {
				switch (seq[1]) {
				case '1':
					return HOME_KEY;
				case '3':
					return DEL_KEY;
				case '4':
					return END_KEY;
				case '5':
					return PAGE_UP;
				case '6':
					return PAGE_DOWN;
				case '7':
					return HOME_KEY;
				case '8':
					return END_KEY;
				}
			}
		} else {
			/*
			 * Arraw up/down/left/right
			 * Home/End
			 */

			/* 3-char sequence */
			switch (seq[1]) {
			case 'A':
				return ARROW_UP;
			case 'B':
				return ARROW_DOWN;
			case 'C':
				return ARROW_RIGHT;
			case 'D':
				return ARROW_LEFT;
			case 'H':
				return HOME_KEY;
			case 'F':
				return END_KEY;
			}
		}
	} else if (seq[0] == 'O') {
		/* Home/End */

		/* 3-char sequnce */
		switch (seq[1]) {
		case 'H':
			return HOME_KEY;
		case 'F':
			return END_KEY;
		}
	}
	return CMD_KEY_ESCAPE;
}

#else

#if 1
#define debug(...)
#else
#define debug printf
#endif

/* for Windows */
int cmd_read_key(void)
{
	INPUT_RECORD input;
	DWORD events;
	HANDLE hStdin = GetStdHandle(STD_INPUT_HANDLE);
	while (ReadConsoleInput(hStdin, &input, 1, &events)) {
		if (input.EventType != KEY_EVENT || !input.Event.KeyEvent.bKeyDown) {
			continue;
		}

		/* check if it's a comman key */
		CHAR c = input.Event.KeyEvent.uChar.AsciiChar;
		if (c != 0) {
			debug("Input: <%c>, ASCII code: <%d>\n", c, c);

			/* check alt+? combination key */
			if (GetAsyncKeyState(VK_MENU) & 0x8000) { /* GPT: alt is pressed  */
				switch (c) {
				case 'b':
					debug("Combination key: ALT + B\n");
					return ALT_B_KEY;
				case 'f':
					debug("Combination key: ALT + F\n");
					return ALT_F_KEY;
				case 'z':
					debug("Combination key: ALT + Z\n");
					return ALT_Z_KEY;
				case 'x':
					debug("Combination key: ALT + X\n");
					return ALT_X_KEY;
				default:
					/* Other <alt+?> do nothing  */
					return 0;
				}
			}
			/* single key */
			return c;
		}

#if 0
		if (0 == c) {
			debug("You press <ctrl> or <alt>? ignore this time\n");
			continue;
		}
#endif

		/* check if is Direction Key */
		WORD vkCode = input.Event.KeyEvent.wVirtualKeyCode;
		switch (vkCode) {
		case VK_UP:
			debug("Direction key: UP\n");
			return ARROW_UP;
		case VK_DOWN:
			debug("Direction key: DOWN\n");
			return ARROW_DOWN;
		case VK_LEFT:
			debug("Direction key: LEFT\n");
			return ARROW_LEFT;
		case VK_RIGHT:
			debug("Direction key: RIGHT\n");
			return ARROW_RIGHT;
		case VK_DELETE:
			debug("Delete key\n");
			return DEL_KEY;
		case VK_HOME:
			debug("Home key\n");
			return HOME_KEY;
		case VK_END:
			debug("End key\n");
			return END_KEY;
		case VK_PRIOR:
			debug("Special key: PAGE UP\n");
			return PAGE_UP;
		case VK_NEXT:
			debug("Special key: PAGE DOWN\n");
			return PAGE_DOWN;
		default:
			break;
		}

#if 0
		/* check key combination */
		DWORD controlKeyState = input.Event.KeyEvent.dwControlKeyState;
		if (controlKeyState & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) {
			printf("alt is pressed now, c is %d<%c>\n", c, c);
			/* Bug: not worked  */
			switch (c) {
			case 'B':
			case 0x06:
				debug("Combination key: ALT + B\n");
				return ALT_B_KEY;
			case 'F':
				debug("Combination key: ALT + F\n");
				return ALT_F_KEY;
			case 'Z':
				debug("Combination key: ALT + Z\n");
				return ALT_Z_KEY;
			case 'X':
				debug("Combination key: ALT + X\n");
				return ALT_X_KEY;
			default:
				break;
			}
		}
#endif
	}

	/* if has no valid input, return 0 */
	return 0;
}
#endif

void cmd_process_keypress(void)
{
	int c = cmd_read_key();

	switch (c) {
	case HOME_KEY:
		zlog_vty("Home\n");
		cmd_handle_to_line_begin();
		break;
	case END_KEY:
		zlog_vty("End\n");
		cmd_handle_to_line_end();
		break;
	case DEL_KEY:
		zlog_vty("Delete\n");
		cmd_handle_delete();
		break;
	case ARROW_LEFT:
		zlog_vty("<-\n");
		cmd_handle_left();
		break;
	case ARROW_RIGHT:
		zlog_vty("->\n");
		cmd_handle_right();
		break;
	case ARROW_UP:
		zlog_vty("Up\n");
		cmd_handle_up();
		break;
	case ARROW_DOWN:
		zlog_vty("Down\n");
		cmd_handle_down();
		break;
	case PAGE_UP:
		zlog_vty("Page up\n");
		break;
	case PAGE_DOWN:
		zlog_vty("Page down\n");
		break;

	/* Alt+<?> */
	case ALT_B_KEY:
		zlog_vty("Alt-B\n");
		cmd_handle_backward_word();
		break;
	case ALT_F_KEY:
		zlog_vty("Alt-F\n");
		cmd_handle_forward_word();
		break;
	case ALT_Z_KEY:
		zlog_vty("Alt-Z\n");
		cmd_handle_backward_word();
		break;
	case ALT_X_KEY:
		zlog_vty("Alt-X\n");
		cmd_handle_forward_word();
		break;

	/* Single key */
	case CMD_KEY_ESCAPE:
		zlog_vty("Just a single <escape>\n");
		break;
	case CMD_KEY_BACKSPACE:
	case CMD_KEY_CTRL_H:
		zlog_vty("Backspace\n");
		cmd_handle_backspace();
		break;
	case CMD_KEY_TAB:
		zlog_vty("Tab or ctrl-i\n");
		cmd_handle_tab();
		break;
	case CMD_KEY_QUERY:
		zlog_vty("Query key <?>\n");
		cmd_handle_query();
		break;
	case CMD_KEY_LF:
		zlog_vty("Key LF\n");
		cmd_handle_enter();
		break;
	case CMD_KEY_CR:
		zlog_vty("Key CR\n");
		cmd_handle_enter();
		break;
	/* Ctrl-<?> */
	case CMD_KEY_CTRL_A:
		zlog_vty("ctrl-a\n");
		cmd_handle_to_line_begin();
		break;
	case CMD_KEY_CTRL_E:
		zlog_vty("ctrl-e\n");
		cmd_handle_to_line_end();
		break;
	case CMD_KEY_CTRL_W:
		zlog_vty("ctrl-w\n");
		cmd_handle_del_prev_word();
		break;
	case CMD_KEY_CTRL_U:
		zlog_vty("ctrl-u\n");
		cmd_handle_kill_line();
		break;
	case CTRL('c'):
		printf("ctrl-c exit\n");
		exit(0);
		break;
	case CTRL('d'):
		zlog_vty("ctrl-d exit\n");
		cmd_handle_delete();
		break;
	case CTRL('k'):
		zlog_vty("ctrl-k exit\n");
		cmd_handle_kill_line();
		break;
	case CTRL('l'):
		zlog_vty("ctrl-l exit\n");
		cmd_handle_clear_screen();
		break;
	case CTRL('n'):
		zlog_vty("ctrl-n\n");
		switch_to_prev_cmdline();
		break;
	case CTRL('p'):
		zlog_vty("ctrl-p\n");
		switch_to_next_cmdline();
		break;
	case CTRL('r'):
		zlog_vty("ctrl-r todo: search in history\n");
		cmd_handle_search_history();
		break;

#if 0
	case CTRL('v'):
		printf("ctrl-v exit\n");
		break;
#endif
	case CTRL('z'):
		zlog_vty("ctrl-z exit\n");
		/* cmd_handle_switch_view_to_root(); */
		break;
#if 0
	case 'q':
		printf("q => quit\n");
		exit(0);
		break;
#endif
	default:
		zlog_vty("Single %d ( %c )\n", c, c);
		cmd_handle_insert(c);
		break;
	}
}


#if SHELL_MODE

#define debugr(fmt, args...) printf(Red fmt None, ##args)

char **get_input(char *);
int cd(char *);

char **get_input(char *input) {
	static char *command[8] = {NULL};
	char *separator = " ";
	char *parsed;
	int index = 0;

	memset(command, 0, 8 * sizeof(char *));

	parsed = strtok(input, separator);
	while (parsed != NULL) {
		if (index >= 8) {
			printf("Error: only 8 token now\n");
			goto end;
		}
		command[index] = parsed;
		index++;

		parsed = strtok(NULL, separator);
	}
end:
	command[index] = NULL;
	return command;
}

void free_input(char **command)
{
	int i = 0;
	while (i < 8) {
		if (command[i] == NULL) {
			return;
		} else {
			free(command[i]);
			command[i] = NULL;
		}
	}
}

int cd(char *path) {
	if (!path) {
		debugr("my builtin cd should have path parameter\n");
		return 0;
	}
	return chdir(path);
}

void cmd_process_line(void)
{
	char **command = NULL;
	char *input = NULL;
	pid_t child_pid = 0;

	while (1) {
		input = readline(Yellow "(shell_mode)# " None);
		if (input == NULL) {  /* Exit on Ctrl-D */
			debugr("readline return null\n");
			printf("\n");
			exit(0);
		}

		command = get_input(input);

		if (!command[0]) {
			/* handle empty commands */
			free(input);
			free_input(command);
			continue;
		}

		if (strcmp(command[0], "cd") == 0) {
			if (cd(command[1]) < 0) {
				perror(command[1]);
			}

			/* Skip the fork */
			continue;
		}

		if (strcmp(command[0], "exit") == 0) {
			/* exit(0); */
			free(input);
			free_input(command);

			set_mode(CMD_MODE);
			prompt();
			break;
		}

		child_pid = fork();
		if (child_pid < 0) {
			perror("Fork failed");
			exit(1);
		}

		if (child_pid == 0) {
			/* Never returns if the call is successful */
			if (execvp(command[0], command) < 0) {
				perror(command[0]);
				exit(1);
			}
		} else {
			int stat_loc = 0;
			waitpid(child_pid, &stat_loc, WUNTRACED);
		}

		free(input);
		free_input(command);
	}
}
#endif

void cmd_loop(void)
{
	prompt();
	while (1) {
#if SHELL_MODE
		if (vty_mode == CMD_MODE) {
			cmd_process_keypress();
		} else {
			disable_raw_mode();
			cmd_process_line();
		}
#else
		cmd_process_keypress();
#endif
	}
}

int main()
{
	init_stdio();
	init_prompt();
	init_zlog(200);
	enable_raw_mode();
	welcome();
	cmd_loop();
	return 0;
}
