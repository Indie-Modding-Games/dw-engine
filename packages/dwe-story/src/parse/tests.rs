use super::*;

#[test]
fn reads_one_expression() {
    let condition = parse_expr("not story.trigger(3) and story.var(2) >= 1").unwrap();
    assert!(matches!(condition, Expr::Binary(BinOp::And, ..)));
    assert!(parse_expr("1, 2").is_err());
    assert!(matches!(
        parse_expr("story.var(2) >="),
        Err(Error::Syntax { line: 1, .. })
    ));
}

#[test]
fn reads_statements_with_their_comments() {
    let block = parse_chunk(
        "-- header\nstory.set_var(5, 1) -- var, value\nif routines.at_0010() == ENDED then return ENDED end -- jump_and_link\nreturn -- jump_return\n",
    )
    .unwrap();
    assert_eq!(block[0].kind, StmtKind::Comment("header".into()));
    assert_eq!(block[1].comment.as_deref(), Some("var, value"));
    let StmtKind::If { arms, otherwise } = &block[2].kind else {
        panic!("{:?}", block[2]);
    };
    assert!(otherwise.is_none());
    assert_eq!(arms[0].1[0].comment, None);
    assert_eq!(block[2].comment.as_deref(), Some("jump_and_link"));
    assert_eq!(block[3].kind, StmtKind::Return(vec![]));
    assert_eq!(block[3].comment.as_deref(), Some("jump_return"));
}

#[test]
fn binds_like_lua() {
    let block = parse_chunk("x = not a and b or c == 1").unwrap();
    let StmtKind::Assign { value, .. } = &block[0].kind else {
        panic!()
    };
    let Expr::Binary(BinOp::Or, left, right) = value else {
        panic!("{value:?}")
    };
    assert!(
        matches!(left.as_ref(), Expr::Binary(BinOp::And, l, _) if matches!(l.as_ref(), Expr::Not(_)))
    );
    assert!(matches!(right.as_ref(), Expr::Binary(BinOp::Eq, _, _)));
}

#[test]
fn fails_with_the_line() {
    let error = parse_chunk("story.a()\nfor i = 1, 2 do end").unwrap_err();
    assert_eq!(error.to_string(), "line 2: 'for' where a value goes");
    let error = parse_chunk("story.a()\nx").unwrap_err();
    assert_eq!(error.to_string(), "line 2: a statement that is not a call");
}
