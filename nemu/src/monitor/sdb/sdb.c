/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <isa.h>
#include <cpu/cpu.h>
#include <readline/readline.h>
#include <readline/history.h>
#include "sdb.h"
#include <memory/vaddr.h>

static int is_batch_mode = false;

void init_regex();
void init_wp_pool();

/* We use the `readline' library to provide more flexibility to read from stdin. */
static char* rl_gets() {
  static char *line_read = NULL;

  if (line_read) {
    free(line_read);
    line_read = NULL;
  }

  line_read = readline("(nemu) ");

  if (line_read && *line_read) {
    add_history(line_read);
  }

  return line_read;
}

static int cmd_c(char *args) {
  cpu_exec(-1);
  return 0;
}


static int cmd_q(char *args) {
  nemu_state.state = NEMU_QUIT;
  return -1;
}

static int cmd_help(char *args);
static int cmd_si(char *args);
static int cmd_info(char *args);
static int cmd_x(char *args);
static int cmd_p(char *args);

static struct {
  const char *name;
  const char *description;
  int (*handler) (char *);
} cmd_table [] = {
  { "help", "Display information about all supported commands", cmd_help },
  { "c", "Continue the execution of the program", cmd_c },
  { "q", "Exit NEMU", cmd_q },
  { "si","Let the program execute N instructions and then pause its execution",cmd_si},
  { "info","Enter 'info r' to print the register status or enter 'info w' to print the monitor point information",cmd_info},
  { "x","Scan memory.input'x 4 'Base Address''to Starting from the initial memory address, output N consecutive 4-bytes in hexadecimal form",cmd_x},
  { "p","p EXPR , Calculate the expression",cmd_p},
};

#define NR_CMD ARRLEN(cmd_table)

static int cmd_help(char *args) {
  /* extract the first argument */
  char *arg = strtok(NULL, " ");
  int i;

  if (arg == NULL) {
    /* no argument given */
    for (i = 0; i < NR_CMD; i ++) {
      printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
    }
  }
  else {
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(arg, cmd_table[i].name) == 0) {
        printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
        return 0;
      }
    }
    printf("Unknown command '%s'\n", arg);
  }
  return 0;
}

static int cmd_si(char *args)
{
  char *arg = strtok(NULL," ");
  int num;

  if(arg == NULL)
  {
    cpu_exec(1);
    printf("you have executed 1 steps\n");
    return 0;
  }
  else
  {
    num = atoi(arg);
    cpu_exec(num);
    printf("you have executed %d steps\n",num);
    return 0;
  }
}

static int cmd_info(char *args)
{
  char *arg = strtok(NULL," ");

  // 添加对arg是否为NULL的检查
  if(arg == NULL)
  {
    printf("Error: info command requires a parameter. Use 'info r' or 'info w'\n");
    return 0;
  }

  if(strcmp(arg, "r")==0)
  {
    isa_reg_display();
    return 0;
  }
  else if(strcmp(arg, "w")==0)
  {
    printf("Watchpoint functionality not implemented yet.\n");
    return 0;
  }
  else
  {
    printf("Unknown parameter '%s'. Choose 'r' or 'w'.\n", arg);
    return 0;
  }
}

static int cmd_x(char *args)
{
  char *N = strtok(NULL," ");
  char *EXPR = strtok(NULL," ");
  int n;
  vaddr_t addr;
  if(N == NULL || EXPR == NULL)
  {
    printf("Error: x command requires a parameter. please input right parameter.\n");
    return 0;
  }
  else
  {
    sscanf(N,"%d",&n);
    sscanf(EXPR,"%x",&addr);
    if(addr + n*4 <= 0x87ffffff)
    {
      for(int i = 0;i < n;i ++)
      {
        printf("Memory addr:0x%x   value:%08x\n",addr,vaddr_read(addr, 4));
        addr += 4;
      }
      return 0;
    }
    else
    {
      printf("The address should be between 0x80000000 and 0x87ffffff\n");
      printf("One memory need 4 bytes, after execution, it exceeds 0x87ffffff\n");
      return 1;
    }
  }
}

static int cmd_p(char *args)
{
  bool success;
  if(args == NULL)
  {
    printf("Error: p command requires a parameter. please input EXPR\n");
    return 0;
  }
  else
  {
    word_t result = expr(args,&success);

    if(success == false) printf("invalid expression\n");
    else  printf("%u\n",result);
    
    return 0;
  }
}

void sdb_set_batch_mode() {
  is_batch_mode = true;
}

void sdb_mainloop() {
  if (is_batch_mode) {
    cmd_c(NULL);
    return;
  }

  for (char *str; (str = rl_gets()) != NULL; ) {
    char *str_end = str + strlen(str);

    /* extract the first token as the command */
    char *cmd = strtok(str, " ");
    if (cmd == NULL) { continue; }

    /* treat the remaining string as the arguments,
     * which may need further parsing
     */
    char *args = cmd + strlen(cmd) + 1;
    if (args >= str_end) {
      args = NULL;
    }

#ifdef CONFIG_DEVICE
    extern void sdl_clear_event_queue();
    sdl_clear_event_queue();
#endif

    int i;
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(cmd, cmd_table[i].name) == 0) {
        if (cmd_table[i].handler(args) < 0) { return; }
        break;
      }
    }

    if (i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
  }
}

void test_expr()
{
  FILE *fp = fopen("/home/forest/Desktop/ysyx-workbench/nemu/tools/gen-expr/input","r");
  if(fp == NULL)  perror("test_expr error");

  word_t correct_result = 0;
  char *str = 0;
  ssize_t EXPR = 0;
  size_t len = 0;
  bool success;

  while (true)
  {
    if(fscanf(fp,"%u",&correct_result) == -1) break;
    EXPR = getline(&str,&len,fp);
    str[EXPR - 1] = '\0';

    word_t result = 0;
    result = expr(str,&success);
    assert(success);
    if(result != correct_result)
    {
      puts(str);
      printf("expected: %u, got: %u\n", correct_result, result);
      assert(0);
    }
  }
  
  fclose(fp);
  if (str) free(str);

  Log("expr test pass");
}

void init_sdb() {
  /* Compile the regular expressions. */
  init_regex();

  //test_expr();

  /* Initialize the watchpoint pool. */
  init_wp_pool();
}
