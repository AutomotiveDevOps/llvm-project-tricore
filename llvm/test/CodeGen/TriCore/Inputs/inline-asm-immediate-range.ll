define void @over() {
  call void asm sideeffect "# $0", "@3Ks4"(i32 8)
  ret void
}
