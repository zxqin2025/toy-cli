use log::debug;

type NodeLink<'a> = Option<&'a CmdNode<'a>>;

// Static link list

#[allow(dead_code)]
#[derive(Debug)]
pub struct CmdNode<'a> {
    // head_child: Option<&'a CmdNode<'a>>,
    pub head_child: NodeLink<'a>,
    pub sibling: NodeLink<'a>,

    // Other
    pub name: &'static str,
    pub desc: &'static str,

    pub callback: Option<fn(i32) -> i32>,
}

impl<'a> PartialEq for CmdNode<'a> {
    fn eq(&self, other: &Self) -> bool {
        self.name == other.name
    }
}

impl<'a> CmdNode<'a> {
    const fn new(
        name: &'static str,
        desc: &'static str,
        callback: Option<fn(i32) -> i32>,
        head_child: NodeLink<'a>,
        sibling: NodeLink<'a>,
    ) -> CmdNode<'a> {
        CmdNode {
            head_child: head_child,
            sibling: sibling,
            name,
            desc,
            callback: callback,
        }
    }
}

fn root_show_fn(_index: i32) -> i32 {
    println!("  Show callback");
    return 0;
}

fn show_sslproxy_fn(_index: i32) -> i32 {
    println!("  Show sslproxy callback");
    return 0;
}

fn show_dhcp_fn(_index: i32) -> i32 {
    println!("  Show DHCP callback");
    return 0;
}

fn exit_fn(_index: i32) -> i32 {
    println!("Exit...");
    return 0;
}

static EXIT_NODE: CmdNode<'static> = CmdNode::new("exit", "Exit", Some(exit_fn), None, None);
static EXEC_NODE: CmdNode<'static> =
    CmdNode::new("exec", "Execute node", None, None, Some(&EXIT_NODE));

static DHCP_RELAY_NODE2: CmdNode<'static> =
    CmdNode::new("relay2", "DHCP relay2", Some(show_dhcp_fn), None, None);
static DHCP_RELAY_NODE1: CmdNode<'static> = CmdNode::new(
    "relay1",
    "DHCP relay1",
    Some(show_dhcp_fn),
    None,
    Some(&DHCP_RELAY_NODE2),
);
static DHCP_RELAY_NODE: CmdNode<'static> = CmdNode::new(
    "relay",
    "DHCP relay",
    Some(show_dhcp_fn),
    None,
    Some(&DHCP_RELAY_NODE1),
);
static DHCP_NODE: CmdNode<'static> = CmdNode::new(
    "dhcp",
    "DHCP protocal",
    Some(show_dhcp_fn),
    Some(&DHCP_RELAY_NODE),
    None,
);
static SSLPROXY_NODE: CmdNode<'static> = CmdNode::new(
    "sslproxy",
    "SSL proxy",
    Some(show_sslproxy_fn),
    None,
    Some(&DHCP_NODE),
);
pub static ROOT_NODE: CmdNode<'static> = CmdNode::new(
    "show",
    "Show running system information",
    Some(root_show_fn),
    Some(&SSLPROXY_NODE),
    Some(&EXEC_NODE),
);

#[allow(dead_code)]
fn show(root: &CmdNode) {
    println!("Node [{}], desc: [{}]", root.name, root.desc);
    if let Some(cb) = root.callback {
        let _ = cb(1);
    }

    if let Some(sib) = &root.sibling {
        println!("  Node [{}] has sibling [{}]", root.name, sib.name);
    }

    if let Some(child) = &root.head_child {
        println!("  Node [{}] has child [{}]", root.name, child.name);
    }

    if let Some(sib) = &root.sibling {
        show(sib);
    }

    if let Some(child) = &root.head_child {
        show(child);
    }
}

#[derive(Debug, PartialEq)]
pub enum FindCmdRes {
    Zero,
    One(&'static CmdNode<'static>),
    Multi(Vec<&'static CmdNode<'static>>),
}

/// Return true if found, or else return false
pub fn find_cmd(cmdline: &String) -> FindCmdRes {
    debug!("!!! find cmdline: [{}]", cmdline);

    let cmd: Vec<&str> = cmdline.split_whitespace().collect();
    let cmd_num = cmd.len();

    if cmd_num == 0 {
        debug!("Empt cmdline");
        return FindCmdRes::Zero;
    }

    let mut cur_node = &ROOT_NODE;
    let mut cur_level = 0;
    let mut last_match_node: &CmdNode<'static> = &ROOT_NODE;

    for (idx, cur_cmd) in cmd.iter().enumerate() {
        // match all sibling node at current level
        // to make sure we only match one, or match several cmd node name

        let mut matched_cnt = 0;
        // let mut matched_vec: Vec<&'static str> = vec![];
        let mut matched_vec: Vec<&'static CmdNode<'static>> = vec![];

        loop {
            // if not match cur cmd node, continue match sibling
            if match_prefix(cur_node.name, *cur_cmd) {
                // if match cur cmd node, continue to match all sibling node, to check match only one or several
                debug!("match {}, level {}", cur_node.name, cur_level);

                matched_cnt += 1;
                matched_vec.push(cur_node);
                last_match_node = cur_node;
            }

            match cur_node.sibling {
                // still has sibling
                Some(node) => {
                    // continue to match sibling cmd node name,
                    // util all sibling nodes be checked
                    cur_node = node;
                    continue;
                }

                // has no more sibling
                None => {
                    match matched_cnt {
                        0 => {
                            debug!(
                                "has no more sibling, and not match any prefix [node: {}, token: {}], return false",
                                cur_node.name, *cur_cmd
                            );
                            return FindCmdRes::Zero;
                        }
                        1 => {
                            debug!(
                                "no more sibling, has match only one cmd node, good. Goto next level"
                            );

                            // if cmdline token matched all now, return
                            if idx + 1 == cmd_num {
                                debug!("matched all cmdline token str, good");
                                return FindCmdRes::One(last_match_node);
                            }

                            // Goto next level
                            match last_match_node.head_child {
                                None => {
                                    debug!(
                                        "Still has some cmdline token [cur: {}] not matched, but tree is over[cur_node: {}]",
                                        cur_cmd, cur_node.name
                                    );
                                    return FindCmdRes::Zero;
                                }

                                // next level: has child, update cur_node as head_child
                                Some(node) => {
                                    debug!(
                                        "head child not null [{}], Go to next tree level",
                                        node.name
                                    );
                                    cur_node = node;
                                    break;
                                }
                            }
                        }
                        _ => {
                            // Ambigous word
                            debug!(
                                "no more sibling, matched [{matched_cnt}] cmd node in cur level [{cur_level}]"
                            );
                            return FindCmdRes::Multi(matched_vec);
                        }
                    }
                }
            }
        }
        cur_level += 1;
    }

    // return true;
    return FindCmdRes::Zero;
}

fn match_prefix(cmd_keyword: &str, token: &str) -> bool {
    if cmd_keyword.len() < token.len() {
        return false;
    }
    return cmd_keyword.as_bytes()[..token.len()].eq_ignore_ascii_case(token.as_bytes());
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn show_cmd() {
        show(&ROOT_NODE);
    }

    #[test]
    fn match_cmd() {
        assert_eq!(
            find_cmd(&String::from("show sslproxy")),
            FindCmdRes::One(&SSLPROXY_NODE)
        );
        assert_eq!(
            find_cmd(&String::from("show sslpro")),
            FindCmdRes::One(&SSLPROXY_NODE)
        );
        assert_eq!(
            find_cmd(&String::from("show dhcp")),
            FindCmdRes::One(&SSLPROXY_NODE)
        );

        assert_eq!(find_cmd(&String::from("exec")), FindCmdRes::One(&EXEC_NODE));
        assert_eq!(find_cmd(&String::from("exec aaa")), FindCmdRes::Zero);

        // more test
        // ambigous node

        assert_eq!(
            find_cmd(&String::from("show dhcp relay")),
            // FindCmdRes::Multi(vec!["relay", "relay1", "relay2"])
            FindCmdRes::Multi(vec![&DHCP_RELAY_NODE, &DHCP_RELAY_NODE1, &DHCP_RELAY_NODE2])
        );
        assert_eq!(
            find_cmd(&String::from("sho dhcp relay1")),
            FindCmdRes::One(&DHCP_RELAY_NODE1)
        );
        assert_eq!(
            find_cmd(&String::from("show dhc relay2")),
            FindCmdRes::One(&DHCP_RELAY_NODE2)
        );
    }

    #[test]
    fn show_all_root() {
        let mut cur_root = Some(&ROOT_NODE);
        loop {
            match cur_root {
                None => break,
                Some(node) => {
                    // cmd_printf(Blue"  %-20s %s\n" None, root_tmp->cmd->keyword, root_tmp->cmd->desc);
                    print!("\n\r  node:[{:20}] desc:[{}]", node.name, node.desc);
                    cur_root = node.sibling;
                }
            }
        }
        println!("\n\rShow all root done");
    }
}
