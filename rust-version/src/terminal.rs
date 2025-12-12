use log::debug;

use std::io::Write;

use termion::raw::{IntoRawMode, RawTerminal};
use termion::{event::Key, input::TermRead};

use crate::cmd_node::{CmdNode, FindCmdRes, ROOT_NODE, find_cmd};

// #[allow(dead_code)]
// const RED: &'static str = "\x1b[1;31m";
const GREEN: &'static str = "\x1b[1;32m";
// #[allow(dead_code)]
// const YELLOW: &'static str = "\x1b[1;33m";
const BLUE: &'static str = "\x1b[1;34m";
const NONE: &'static str = "\x1b[0m";

/// print to stdout and flush
macro_rules! cout {
    () => {
        write!(std::io::stdout()).unwrap();
        std::io::stdout().flush().unwrap();
       };
    ($($arg:tt)*) => {{
        write!(std::io::stdout(), $($arg)*).unwrap();
        std::io::stdout().flush().unwrap();

    }};
}

#[allow(dead_code)]
struct Size {
    pub width: u16,
    pub height: u16,
}

pub struct Terminal {
    #[allow(dead_code)]
    size: Size,
    _stdout: RawTerminal<std::io::Stdout>,
    vty_cur_pos: usize,
    vty_cur_len: usize,
    vty_buffer: [char; Terminal::VTY_BUF_LEN],
    last_key_is_ctrl_l: bool, // for ctrl-l clear screen, whether to clear screen scrollback buffer
}

impl Terminal {
    pub fn default() -> Result<Self, std::io::Error> {
        let size: (u16, u16) = termion::terminal_size()?;
        Ok(Self {
            size: Size {
                width: size.0,
                height: size.1.saturating_sub(2),
            },
            _stdout: std::io::stdout().into_raw_mode()?,
            vty_cur_pos: 0,
            vty_cur_len: 0,
            vty_buffer: ['\0'; Terminal::VTY_BUF_LEN],
            last_key_is_ctrl_l: false,
        })
    }

    pub fn run(&mut self) {
        self.prompt();
        loop {
            match self.process_keypress() {
                Err(e) => std::panic::panic_any(e),
                Ok(_) => (),
            }
        }
    }

    fn prompt(&self) {
        // Green
        print!("{GREEN}SG6000# {NONE}");
        std::io::stdout().flush().unwrap();
    }

    fn quit(&mut self) -> Result<(), std::io::Error> {
        self._stdout.suspend_raw_mode()?;
        std::process::exit(0);
    }

    fn process_keypress(&mut self) -> Result<(), std::io::Error> {
        let pressed_key: Key = Terminal::read_key()?;
        match pressed_key {
            Key::Ctrl('q') => {
                print!("Ctrl Q, suspend_raw_mode and exit...\r\n");
                self.quit()?;
            }
            Key::Ctrl('c') => {
                print!("Ctrl C, suspend_raw_mode and exit...\r\n");
                self.quit()?;
            }
            Key::Ctrl('d') => {
                print!("Ctrl D, suspend_raw_mode and exit...\r\n");
                self.quit()?;
            }
            Key::Ctrl('w') => {
                debug!("Ctrl W\r");
                self.delete_prev_word();
            }
            Key::Ctrl('a') => {
                debug!("Ctrl A\r");
                self.move_cursor_to_line_begin()
            }
            Key::Ctrl('e') => {
                debug!("Ctrl E\r");
                self.move_cursor_to_line_end();
            }
            Key::Ctrl('u') => {
                debug!("Ctrl U\r");
                self.kill_line();
            }
            Key::Ctrl('l') => {
                debug!("Ctrl L\r");
                self.clear_screen();
            }
            Key::Esc => {
                debug!("Esc\r");
            }
            Key::Delete => {
                debug!("Delete\r");
                self.do_delete();
            }
            Key::Backspace => {
                debug!("Backspace\r");
                self.do_backspace();
            }
            Key::Up => {
                debug!("Up\r");
            }
            Key::Down => {
                debug!("Down\r");
            }
            Key::Left => {
                debug!("Left\r");
                self.move_cursor_left();
            }
            Key::Right => {
                debug!("Right\r");
                self.move_cursor_right();
            }
            Key::Home => {
                debug!("Home\r");
                self.move_cursor_to_line_begin()
            }
            Key::End => {
                debug!("End\r");
                self.move_cursor_to_line_end();
            }
            Key::PageUp => {
                debug!("PageUp\r");
            }
            Key::PageDown => {
                debug!("PageDown\r");
            }
            Key::CtrlLeft | Key::AltLeft | Key::Alt('f') => {
                debug!("Ctrl/Alt left(f)\r");
                self.move_cursor_backward_word();
            }
            Key::CtrlRight | Key::AltRight | Key::Alt('b') => {
                debug!("Ctrl/Alt right(b)\r");
                self.move_cursor_forward_word();
            }
            Key::Char(c) => {
                self.process_common_char(c);
            }
            _ => {
                debug!("Other Key\r");
            }
        }

        match pressed_key {
            Key::Ctrl('l') => {
                // self.last_key_is_ctrl_l = true;
            }
            _ => {
                self.last_key_is_ctrl_l = false;
            }
        }
        Ok(())
    }

    fn process_common_char(&mut self, c: char) {
        let b = c as u8;
        debug!("Binary: {0:08b} ASCII: {0:#03} Character: {1:#?}\r", b, c);
        match c {
            // Enter: execute cmd and new line begin
            '\n' => {
                self.execute_cmdline();
            }
            // Tab: show suggestion and tips
            '\t' => {
                debug!("Tab: auto completion(TODO)");
                self.do_tab();
            }
            // Common char insert
            _ => {
                self.do_insert(c);
            }
        }
    }

    fn read_key() -> Result<Key, std::io::Error> {
        loop {
            if let Some(key) = std::io::stdin().lock().keys().next() {
                return key;
            }
        }
    }

    // print one char and flush
    fn put_one(&mut self, c: char) {
        cout!("{c}");
    }

    // move cursor left and flush
    fn back_one(&mut self) {
        cout!("\u{0008}"); // \b
    }

    // print one char
    fn put_one0(&mut self, c: char) {
        print!("{c}");
    }

    // move cursor left
    fn back_one0(&mut self) {
        print!("\u{0008}"); // \b
    }

    fn move_cursor_to_line_begin(&mut self) {
        for _ in 0..self.vty_cur_pos {
            self.back_one0();
        }
        std::io::stdout().flush().unwrap();
        self.vty_cur_pos = 0;
    }

    fn move_cursor_to_line_end(&mut self) {
        let len = self.vty_cur_len - self.vty_cur_pos;
        for i in 0..len {
            self.put_one0(self.vty_buffer[self.vty_cur_pos + i]);
        }
        std::io::stdout().flush().unwrap();
        self.vty_cur_pos = self.vty_cur_len;
    }

    fn move_cursor_left(&mut self) {
        if self.vty_cur_pos > 0 {
            self.vty_cur_pos -= 1;
            self.back_one();
        }
    }
    fn move_cursor_right(&mut self) {
        if self.vty_cur_pos < self.vty_cur_len {
            self.put_one(self.vty_buffer[self.vty_cur_pos]);
            self.vty_cur_pos += 1;
        }
    }

    fn move_cursor_forward_word(&mut self) {
        while self.vty_cur_pos != self.vty_cur_len && self.vty_buffer[self.vty_cur_pos] != ' ' {
            // self.move_cursor_right();
            self.put_one0(self.vty_buffer[self.vty_cur_pos]);
            self.vty_cur_pos += 1;
        }
        while self.vty_cur_pos != self.vty_cur_len && self.vty_buffer[self.vty_cur_pos] == ' ' {
            self.put_one0(self.vty_buffer[self.vty_cur_pos]);
            self.vty_cur_pos += 1;
        }
        std::io::stdout().flush().unwrap();
    }

    fn move_cursor_backward_word(&mut self) {
        while self.vty_cur_pos > 0 && self.vty_buffer[self.vty_cur_pos - 1] == ' ' {
            // self.cursor_back_one();
            self.back_one0();
            self.vty_cur_pos -= 1;
        }
        while self.vty_cur_pos > 0 && self.vty_buffer[self.vty_cur_pos - 1] != ' ' {
            self.back_one0();
            self.vty_cur_pos -= 1;
        }
        std::io::stdout().flush().unwrap();
    }

    fn do_tab(&mut self) {
        if self.is_comment_line() {
            debug!("\rcomments line, do not try complete");
            return;
        }

        if !self.is_all_space_after_cursor() {
            debug!("\rNo: not all space is after cursor");
            return;
        }

        self.try_complete();
    }

    fn is_comment_line(&self) -> bool {
        for i in 0..self.vty_cur_len {
            /* Skip space */
            if self.vty_buffer[i] == ' ' {
                continue;
            }
            /* Check the first non-space char is # */
            if self.vty_buffer[i] == '#' {
                return true;
            } else {
                return false;
            }
        }
        /* empty line, all buffer is whitespace */
        return false;
    }

    fn is_all_space_after_cursor(&self) -> bool {
        for i in self.vty_cur_pos..self.vty_cur_len {
            if self.vty_buffer[i] != ' ' {
                return false;
            }
        }
        return true;
    }

    fn tab_all_root_nodes_and_redrawline(&mut self) {
        print!("\n\r");
        let mut cur_root = Some(&ROOT_NODE);
        loop {
            match cur_root {
                None => break,
                Some(node) => {
                    print!("  {BLUE}{:<20} {}{NONE}\n\r", node.name, node.desc);
                    cur_root = node.sibling;
                }
            }
        }
        self.prompt();
        self.redraw_line();
    }

    // zxqin:
    // 1. pos is not a space

    // 1.1 if only one item:
    // 1.1.1 word not full: complete it and add a space
    // 1.1.2 word is  full: just add a space

    // 1.2 if several items:
    // print items and redraw cmd line

    // 2. pos is a space

    // 2.1 if only one item
    // good, should next node or nodes
    // 2.2 if many items
    // do nothing(because ambigous words)
    fn try_complete(&mut self) {
        debug!("TODO: try_complete");

        if self.is_cmdline_empty() {
            self.tab_all_root_nodes_and_redrawline();
            return;
        }

        // Convert cur vty buffer line to a String
        let null_pos = self
            .vty_buffer
            .iter()
            .position(|&c| c == '\0')
            .unwrap_or(self.vty_cur_len);
        let cmdline: String = self.vty_buffer[0..null_pos].iter().collect();

        let res = find_cmd(&cmdline);
        match res {
            FindCmdRes::Zero => {
                debug!("Not match any cmd node, do nothing here");
                return;
            }
            FindCmdRes::One(node) => {
                debug!("Match only one cmd node");
                self.try_tab_and_match_only_one(&cmdline, node);
                return;
            }
            FindCmdRes::Multi(vec_cmdnode) => {
                debug!("Matched several cmd node");

                self.try_tab_and_match_several_nodes(&cmdline, vec_cmdnode);
                return;
            }
        }
    }

    fn try_tab_and_match_several_nodes(
        &mut self,
        cmdline: &String,
        vec_cmdnode: Vec<&'static CmdNode<'static>>,
    ) {
        let last_token = cmdline.split_whitespace().last().unwrap();
        let last_token_len = last_token.len();

        // 1. complete to the longest common prefix
        let vec_str: Vec<&str> = vec_cmdnode.iter().into_iter().map(|c| c.name).collect();
        let longest_prefix = get_longest_common_prefix(&vec_str);
        if last_token_len < longest_prefix.len() {
            for c in longest_prefix.chars().skip(last_token_len) {
                self.do_insert(c);
            }
        }

        // When cur pos is a space, and match someone whole cmd node name, do nothing
        let cur_char_is_space = { self.vty_buffer[self.vty_cur_pos - 1] == ' ' };
        if cur_char_is_space {
            let shortest_len_in_option_list = vec_str.iter().map(|s| s.len()).min().unwrap();

            // Match list has one cmd node(len %d) match the whole last token
            if last_token_len == shortest_len_in_option_list {
                debug!(
                    "Match list has one cmd node(len %d) match the whole last token [{}]",
                    last_token
                );
                return;
            }
        }

        // 2. show all options
        print!("\n\r");
        for a in vec_cmdnode {
            print!("  {BLUE}{:<20} {}{NONE}\n\r", a.name, a.desc);
        }
        self.prompt();
        self.redraw_line();
    }

    fn try_tab_and_match_only_one(&mut self, cmdline: &String, node: &'static CmdNode<'static>) {
        let last_token = cmdline.split_whitespace().last().unwrap();
        let last_token_len = last_token.len();
        let node_len = node.name.len();
        assert!(last_token_len <= node_len);

        let cur_char_is_space = { self.vty_buffer[self.vty_cur_pos - 1] == ' ' };
        let matched_whole_word = last_token_len == node_len;

        if cur_char_is_space {
            // Should tab show all options, or if just one, complete the one
            match node.head_child {
                None => {
                    debug!("No more head child, tab do nothing");
                }
                Some(head_child_node) => {
                    debug!("Check if head child has some sibling");
                    // if just one(only head child), complete it and give a space
                    // if has sibling, show all options and redraw line
                    self.try_tab_and_match_only_one_and_node_has_head_child(head_child_node);
                }
            }
            return;
        } else {
            // Last token len <= matched cmd node name
            if matched_whole_word {
                // Match a full word, Give a whitespace
                self.do_insert(' ');
            } else {
                // Complete the whole word, and give a whitespace
                let to_insert_str = node.name.get(last_token_len..).unwrap();
                for c in to_insert_str.chars() {
                    self.do_insert(c);
                }
                self.do_insert(' ');
            }
            return;
        }
    }

    fn try_tab_and_match_only_one_and_node_has_head_child(
        &mut self,
        head_child_node: &'static CmdNode<'static>,
    ) {
        match head_child_node.sibling {
            None => {
                // Complete this word and give a space
                for c in head_child_node.name.chars() {
                    self.do_insert(c);
                }
                self.do_insert(' ');
            }
            Some(node) => {
                // has sibling, show all options and redraw line

                // 1. show head_child_node first
                print!("\n\r");
                print!(
                    "  {BLUE}{:<20} {}{NONE}\n\r",
                    head_child_node.name, head_child_node.desc
                );

                // 2. show all siblings, loop
                let mut cur_sib = Some(node);
                loop {
                    match cur_sib {
                        None => break,
                        Some(node) => {
                            print!("  {BLUE}{:<20} {}{NONE}\n\r", node.name, node.desc);
                            cur_sib = node.sibling;
                        }
                    }
                }

                // 3. redraw line
                self.prompt();
                self.redraw_line();
            }
        }
    }

    #[allow(dead_code)]
    fn test_complete_cursor(&mut self) {
        if false {
            // move to next line
            print!("\n");
            // clear cur line all chars, and move head
            print!("\x1b[2K");
            // move head again?
            print!("\r");
            // print some completion optional items
            let item_cnt = self.vty_cur_pos / 2;
            for i in 0..item_cnt {
                print!("item{}\t", i);
            }
            // move to last line
            print!("\x1b[1A");
            // move head
            print!("\r");
            // move right some chars
            // "SG6000# "
            let right_cnt = 8 + self.vty_cur_pos;
            print!("\x1b[{}C", right_cnt);
            std::io::stdout().flush().unwrap();

            // TODO: if show tab already, press other ctrl key should clear tab show item?
            // Ctrl-U
            // In bash, if has more than one items, tab will print items and print cmdline again
            // So we should record sth?
        } else {
            let item_cnt = self.vty_cur_pos / 2;

            // print some completion optional items
            if item_cnt > 0 {
                // move to next line
                print!("\n\r");
                for i in 0..item_cnt {
                    print!("{BLUE}item{}\t{NONE}", i);
                }
                // newline and redraw line
                print!("\n\r");
                self.prompt();
                self.redraw_line();
            }
        }
    }

    fn redraw_line(&mut self) {
        // cmdline
        for i in 0..self.vty_cur_len {
            print!("{}", self.vty_buffer[i]);
        }
        for _ in 0..(self.vty_cur_len - self.vty_cur_pos) {
            self.back_one0();
        }
        std::io::stdout().flush().unwrap();
    }

    fn is_cmdline_empty(&self) -> bool {
        if self.vty_cur_len == 0 || self.is_all_vty_buffer_filled_space() {
            return true;
        }
        return false;
    }

    fn is_all_vty_buffer_filled_space(&self) -> bool {
        for i in 0..self.vty_cur_len {
            if self.vty_buffer[i] != ' ' {
                return false;
            }
        }
        return true;
    }

    fn execute_cmdline(&mut self) {
        // execute cmd
        let cmdline: String = match self.vty_buffer.iter().position(|&c| c == '\0') {
            // find the first '\0'
            Some(null_index) => self.vty_buffer[..null_index].iter().collect(),
            // if not find '\0', use the array[0..cur_len]
            None => self.vty_buffer[..self.vty_cur_len].iter().collect(),
        };

        // cout!("\n\rExecute: [{}]", rust_string);
        cout!("\n\rYou input: [{}]\n\r", cmdline);

        // clear vty buffer and prompt
        self.prompt();
        self.vty_cur_pos = 0;
        self.vty_cur_len = 0;
        self.vty_buffer.fill('\0');
    }

    fn delete_prev_word(&mut self) {
        while self.vty_cur_pos > 0 && self.vty_buffer[self.vty_cur_pos - 1] == ' ' {
            self.do_backspace();
        }
        while self.vty_cur_pos > 0 && self.vty_buffer[self.vty_cur_pos - 1] != ' ' {
            self.do_backspace();
        }
    }

    fn do_backspace(&mut self) {
        if self.vty_cur_pos == 0 {
            return;
        }
        self.vty_cur_pos -= 1;
        self.vty_cur_len -= 1;
        self.back_one0();

        // move the rest char to left
        if self.vty_cur_len > self.vty_cur_pos {
            self.vty_buffer.copy_within(
                (self.vty_cur_pos + 1)..(self.vty_cur_len + 1),
                self.vty_cur_pos,
            );
        }
        self.vty_buffer[self.vty_cur_len] = '\0';

        // print the rest char
        let len = self.vty_cur_len - self.vty_cur_pos;
        for i in 0..len {
            self.put_one0(self.vty_buffer[self.vty_cur_pos + i]);
        }
        // erase one char
        print!(" ");
        // move the cursor back
        for _ in 0..(len + 1) {
            self.back_one0();
        }

        std::io::stdout().flush().unwrap();
    }

    fn do_delete(&mut self) {
        if self.vty_cur_pos < self.vty_cur_len {
            self.move_cursor_right();
            self.do_backspace();
        }
    }

    fn do_insert(&mut self, c: char) {
        // sanity check
        if self.vty_cur_len >= Terminal::VTY_BUF_LEN {
            panic!(
                "Error: insert failed, reach the max cmdline buf len limit {}",
                Terminal::VTY_BUF_LEN
            );
        }
        if self.vty_cur_len < self.vty_cur_pos {
            panic!(
                "Fatal error: vty_used_len {} < vty_cur_pos {}",
                self.vty_cur_len, self.vty_cur_pos
            );
        }

        if is_invisible(c) {
            debug!("\ran invisible char, do not insert");
            println!("\ran invisible char, do not insert");
            return;
        }

        // pust char in cursor position, and move the rest char to right
        // copy [pos, len] => [pos + 1, len + 1]
        let mv_size = self.vty_cur_len - self.vty_cur_pos;
        if mv_size > 0 {
            self.vty_buffer
                // C: memmove(&vty_buffer[vty_cur_pos + 1], &vty_buffer[vty_cur_pos], size)
                // copy_within(from .. end, to)
                .copy_within(self.vty_cur_pos..self.vty_cur_len, self.vty_cur_pos + 1);
        }
        self.vty_buffer[self.vty_cur_pos] = c;

        for i in 0..mv_size + 1 {
            print!("{}", self.vty_buffer[self.vty_cur_pos + i]);
        }
        for _ in 0..mv_size {
            // cursor move back, length mv_size
            print!("\u{0008}");
        }
        std::io::stdout().flush().unwrap();

        self.vty_cur_pos += 1;
        self.vty_cur_len += 1;
    }

    fn kill_line(&mut self) {
        // while self.vty_cur_pos > 0 {
        //     self.do_backspace();
        // }
        // return;

        if self.vty_cur_pos == 0 {
            return;
        }

        let len = self.vty_cur_len - self.vty_cur_pos;

        // 1. move cursor the line begin
        for _ in 0..self.vty_cur_pos {
            self.back_one0();
        }

        // 2. print chars after old cursor position
        for i in self.vty_cur_pos..self.vty_cur_len {
            self.put_one0(self.vty_buffer[i]);
        }

        // 3. erase chars
        for _ in 0..self.vty_cur_pos {
            print!(" ");
        }
        std::io::stdout().flush().unwrap();

        // 4. move cursor back to the begin
        for _ in 0..self.vty_cur_len {
            self.back_one0();
        }
        std::io::stdout().flush().unwrap();

        // Array memory set: move the rest char to left
        if len != 0 {
            self.vty_buffer
                .copy_within(self.vty_cur_pos..self.vty_cur_len, 0);
        }
        self.vty_cur_len -= self.vty_cur_pos;
        self.vty_cur_pos = 0;
        self.vty_buffer[self.vty_cur_len] = '\0';
    }

    // if press ctrl-l twice, clear screen buffer
    fn clear_screen(&mut self) {
        // see `man clear`
        if self.last_key_is_ctrl_l {
            // clear screen and clear the scrollback buffer
            print!("\x1b[H\x1b[2J\x1b[3J");
            self.last_key_is_ctrl_l = false;
        } else {
            // just clear the visible part of the screen
            print!("\x1b[H\x1b[2J");
            self.last_key_is_ctrl_l = true;
        }

        std::io::stdout().flush().unwrap();
        self.prompt();
        self.vty_cur_pos = 0;
        self.vty_cur_len = 0;
        // self.vty_buffer.fill('\0');
    }

    const VTY_BUF_LEN: usize = 1024;
}

fn get_longest_common_prefix(strs: &Vec<&str>) -> String {
    if strs.is_empty() {
        return String::new();
    }

    // The first str as the basic line
    let mut prefix_len = strs[0].len();

    for s in &strs[1..] {
        let common_len = strs[0]
            .chars()
            .zip(s.chars())
            .take_while(|(a, b)| a == b)
            .count();

        prefix_len = prefix_len.min(common_len);

        if prefix_len == 0 {
            break;
        }
    }

    strs[0].chars().take(prefix_len).collect()
}

fn is_invisible(c: char) -> bool {
    if c.is_control() {
        return true;
    }
    if c.is_whitespace()
        && matches!(c, '\u{200B}'..='\u{200F}' | '\u{2028}'..='\u{202F}' | '\u{205F}' | '\u{2060}' | '\u{FEFF}' | '\u{180E}')
    {
        return true;
    }
    false
}
