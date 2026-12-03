#ifndef SAROO_FPGA80_UPGRADE_H
#define SAROO_FPGA80_UPGRADE_H

/* Pin these to one reviewed Quartus RBF. The pair inspector checks the same
 * values against the completed FPGA build before an upgrade is distributed. */
#define FPGA80_UPGRADE_FILE "/SAROO/update/SSMaster80.rbf"
#define FPGA80_ATTEMPT_FILE "/SAROO/update/SSMaster80.attempt"
#ifndef FPGA80_RBF_BYTES
#define FPGA80_RBF_BYTES 124910u
#endif
#define FPGA80_FLASH_BYTES 126976u
#ifndef FPGA80_RBF_SHA256
#define FPGA80_RBF_SHA256 "4f15561b843ed7c25745d798f983f20dc076c08ce093906e5658d86de58981bc"
#endif
#ifndef FPGA80_FLASH_SHA256
#define FPGA80_FLASH_SHA256 "6701d6e4ab85ebdc2f7b62cdc26641f7eaff06dc5df4a5ab2d085f858c0fa2ce"
#endif

#endif
