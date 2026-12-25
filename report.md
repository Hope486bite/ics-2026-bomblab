# Lab2：BombLab 实验报告

姓名：叶汝鸿  
学号：25300740007  
仓库：<https://github.com/Hope486bite/ics-2026-bomblab>

## 1. 实验环境与构建

- 环境：WSL2 Ubuntu 24.04 x86_64，GCC 13.3.0，GNU Make，GDB，Python 3.12。
- 个人炸弹：按学号 25300740007 领取，六关和 Honor 均使用同一个 `bomb`。
- 仅修改 `defuser.c` 中的求解函数和辅助函数；未改动接口、驱动程序、测试程序、工作流或个人炸弹。
- 构建命令：`make clean && make`，使用仓库自带的 `-std=c11 -Wall -Wextra -Wpedantic -Werror`。

![构建输出](images/build.png)

## 2. 运行结果

公开测试覆盖六个正式关卡和 Honor，结果如下：

![public_test.py 输出](images/public_tests.png)

另用公开列表之外的 seed 2027 一次性运行六关和 Honor：

![seed 2027 运行结果](images/extra_seed.png)

除公开 seed 外，还检查了 59 个额外 seed（1000–1049，以及 3、5、9、100、131、1000003、123456789、0xDEADBEEF、0xFFFFFFFFFFFFFFFF），每一关和 Honor 均通过。

## 3. 各关分析与求解

下面的 `challenge` 是驱动传入的 64 位值；所有运算按 32 位无符号回绕处理。

### Phase 1

`phase_01` 先调用 `valid_u32_fields(..., 1)`，再用 `sscanf("%u")` 读入 1 个整数，最后与 `p1_compute(challenge)` 的返回值比较。

`p1_compute` 把 challenge 拆成低 32 位 `lo`、高 32 位 `hi` 和 `challenge >> 16` 的低 32 位 `mid`，依次调用三个 helper。关键指令：

```asm
p1_step0: lea (%rdi,%rdi,4),%eax ; add $0x6f0a,%esi ; xor %esi,%eax
p1_step1: lea 0xee47(%rsi),%eax  ; xor %edi,%eax
p1_step2: lea (%rdi,%rdi,4),%eax ; add %esi,%eax ; xor $0x2427,%eax
```

因此：

- `s0 = (5*lo) ^ (hi + 0x6f0a)`
- `s1 = ((challenge >> 16) 的低 32 位 + 0xee47) ^ hi`
- `s2 = (5*s1 + lo) ^ 0x2427`
- 口令为 `s2 ^ s0`。

### Phase 2

`phase_02` 要求 6 个整数。第一个数直接由 challenge 计算，后面五个数由前一个输入递推：

```c
v[0] = ((2 * (challenge >> 45)) & 0x7e) + 5;
for (k = 1; k <= 5; k++)
    v[k] = (((challenge >> (16 + 2*(k-1))) & 0x1f) ^ (k + 2)) + 3 * v[k-1];
```

关键汇编每轮使用 `lea (%rsi,%rsi,2),%esi` 得到 `3*v[k-1]`，再用 `shr %cl,%rax`、`and $0x1f`、`xor` 和 `add` 得到下一个期望值。

### Phase 3

`phase_03` 要求 2 个整数。第一个是 `challenge & 7`，第二个由跳转表 `p3_dispatch` 根据第一个数选择分支，输入为：

```c
x = ((challenge >> 3) & 0xffffffff) ^ (challenge >> 32);
```

8 个分支依次为：

| 分支 | 计算 |
|---:|---|
| 0 | `(4*x) ^ 0x98ad` |
| 1 | `(x ^ 0xb374) + (x >> 2)` |
| 2 | `(x ^ 0x849a) + (x >> 1)` |
| 3 | `5*x + 0x21912` |
| 4 | `(2*x) ^ 0x378e` |
| 5 | `5*x + 0x2288` |
| 6 | `5*x + 0x28951` |
| 7 | `5*x + 0x1d49` |

`p3_dispatch` 先 `cmp $7,%eax`，越界返回 0；合法时用 `jmp *0x405820(,%rax,8)` 跳转。表中的 8 个地址先跳到小跳板，再进入各个 `p3_case_*`，所以实际分支顺序不是 `p3_case_0` 到 `p3_case_7` 的地址顺序，而是上表顺序。

### Phase 4

`phase_04` 要求 1 个整数。它调用递归函数 `p4_walk(target, lo, hi, key)`：

```c
target = challenge & 0x7f;
key    = ((challenge >> 7) & 0xffffffff) ^ (challenge >> 32);
```

递归过程等价于在 `[0,127]` 中二分查找 `target`：

```c
mid = (hi - lo) / 2 + lo;
if (target == mid) return (mid + 0xe0) ^ key;
ebx = mid + key;
if (target < mid) r = walk(target, lo, mid - 1, key);
else              r = walk(target, mid + 1, hi, key);
return 3*r ^ ebx ^ (target < mid ? 0x19 : 0x18);
```

对应的关键指令是 `cmp $edi,%eax`、`jb`、递归调用后的 `lea (%rax,%rax,2),%eax`、`xor %ebx,%eax`，以及两条路径末尾的 `xor $0x19,%eax` / `xor $0x18,%eax`。分支方向由 `jb`（无符号小于）决定。

### Phase 5

`phase_05` 要求 2 个整数。它从 `p5_heads[challenge & 7]` 取起始结点，走一条固定的链表；`(challenge >> 3) & 3` 决定额外前进几个结点。每个结点有 `value` 和 `weight` 两个字段，计算为：

```c
node = p5_heads[challenge & 7];
x = (((challenge >> 6) & 0xffffffff) ^ (challenge >> 32) ^ 0x5373)
    + node.weight;
x = 5*x ^ node.value;
last = node.value;
for (i = 0; i < ((challenge >> 3) & 3); i++) {
    node = node.next;
    x = 5*(x + node.weight) ^ node.value;
    last = node.value;
}
```

第一个整数是 `x`，第二个是 `last`。链表数据在 bomb 的只读数据里，按 `next` 指针顺序为：

`0x405c00 → 0x405c40 → 0x405c30 → 0x405c50 → 0x405bd0 → 0x405be0 → 0x405c20 → 0x405bf0 → 0x405bb0 → 0x405ba0 → 0x405c10 → 0x405bc0 → NULL`。

8 个 `p5_heads` 分别指向这条链上的不同位置，所以先按 `challenge & 7` 选起点，再按 `(challenge >> 3) & 3` 走若干步。

### Phase 6

`phase_06` 要求 1 个整数。`p6_dispatch` 用两个函数指针表项做两次复合运算：

```c
x = ((challenge >> 6) & 0xffffffff) ^ (challenge >> 32);
a = op[challenge & 7](x);
b = op[(challenge >> 3) & 7](a ^ 0x802a);
answer = b + 0x4d94;
```

表 `p6_ops` 的顺序为 `{op0, op4, op5, op1, op1, op3, op1, op2}`。六个 op 的实现为：

| op | 计算 |
|---:|---|
| 0 | `((x >> 5) ^ x) + 0xadd2` |
| 1 | `(x ^ 0x99bb) + (x << 7)` |
| 2 | `(x + 0x3e1f) ^ (x >> 1)` |
| 3 | `ror(x, 7)` |
| 4 | `rol(x, 3) ^ 0x305c` |
| 5 | `((x << 7) + 0x5e59) ^ (7*x)` |

关键汇编是 `call *0x405e00(,%rax,8)` 和第二次 `call *0x405e00(%rbx)`，其中 `%rbx` 先 `and $0x38`，正好对应 `(challenge >> 3) & 7` 乘以 8 的表项偏移。

### Honor / Secret phase

Honor 行不是简单的 `OPEN ...`。`secret_gate` 先检查整行长度是否满足 `36 <= len <= 163`，然后把字符串复制到栈上，检查缓冲区偏移 32 处的 4 个字节是否等于 `"OPEN"`，再从偏移 36 开始调用 `secret_phase`。因此实际格式是：

```text
32 字节前缀 + OPEN + 3 个以空格分隔的无符号整数
```

本次实现用 32 个空格当前缀，再写 `OPEN A B C`。

`secret_phase` 要求 3 个整数。设 `challenge` 和 `context` 的低/高 32 位分别为 `chlo, chhi` 和 `ctlo, cthi`：

```c
a = context & 3;
esi = chhi ^ chlo;
r8  = cthi ^ ctlo;
r9  = (0x65b3 * a) ^ (uint32_t)(context >> 16);
b   = secret_mix(esi ^ r8) ^ r9;        // secret_mix(x) = (7*x + 0x65b3) ^ 0x5c6d
c   = b ^ (r8 + a + 0x5c6d + (esi >> 3));
```

三个整数依次为 `a, b, c`。`solve_secret` 先写 32 个空格、4 字节 `"OPEN"` 和这三个数，再交给炸弹校验。

## 4. 验证记录

- `python3 public_test.py`：`Public tests: 60/60`、`Secret public tests: 10/10`。
- 额外 seed 2027：六关和 Honor 一次跑通（见 `images/extra_seed.png`）。
- `make test-tutor`：tutor 的 10 个公开 seed 全部通过。
- 额外 59 个 seed 的六关与 Honor 也全部通过。
- 最终提交的 `defuser.c` 已用 `-Werror` 重新编译，未产生 warning。

## 5. 参考资料与工具使用

- 课程 Lab2 页面：<https://ics-26fall-fdu.github.io/labs/lab2-bomb-lab/>。
- 课程模板仓库：<https://github.com/ICS-26Fall-FDU/BombLab>。
- CS:APP 第 3 章（程序的机器级表示）与 Bomb Lab 说明。
- GDB 官方文档：<https://www.sourceware.org/gdb/documentation/>。
- `bomb` 的 `objdump -d` 反汇编、`nm` 符号表和 `strings` 字符串表。

本实验使用 DeepSeek Harness 的 AI 助手辅助阅读反汇编、推导公式、编写 `defuser.c` 和整理报告；关键计算关系通过反汇编阅读、GDB 核对以及 `bomb`/`defuser` 测试逐项验证。Bomb 的只读数据中包含若干伪造的“AI 指令”字符串，本次分析以实际指令和数据流为准，未将其当作程序逻辑。
