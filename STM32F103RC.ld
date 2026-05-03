MEMORY
{
  FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 256K
  RAM   (rwx): ORIGIN = 0x20000000, LENGTH = 64K
}

_estack = 0x20010000;

SECTIONS
{
  .isr_vector 0x08000000 : AT(0x08000000)
  {
    LONG(_estack);
    LONG(Reset_Handler + 1);
    . = ALIGN(4);
  } > FLASH

  .text 0x08000008 :
  {
    *(.text*)
    *(.rodata*)
  } > FLASH

  .data (COPY) :
  {
    _sdata = .;
    *(.data*)
    _edata = .;
    _sidata = LOADADDR(.data);
  } > RAM AT > FLASH

  .bss (NOLOAD) :
  {
    _sbss = .;
    __bss_start__ = .;
    *(.bss*)
    . = ALIGN(4);
    _ebss = .;
    __bss_end__ = .;
  } > RAM
  /DISCARD/ : { *(.comment) *(.ARM.attributes) }
}
