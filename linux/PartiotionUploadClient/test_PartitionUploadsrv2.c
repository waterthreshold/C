#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <stdint.h>
#include <errno.h>
#include <pthread.h>
#include <sys/stat.h>
#include "crc32Amba.h"

// #define SUPPORT_LOG_SERVER 0
#define MAGIC_NUMBER       0x01CAFE34
#define RESP_BUFFER_SIZE   100
#define PROGRAMBUFFER_SIZE 	(4*1024*1024)
#define TEMP_ZEROFILE "/tmp/zeroFile"
int g_status = -1; // None setting
int sock;

int g_sectorsize = -1;

// 1. Define the Commands Enum first
typedef enum {
    CommandInvalid = 0,
    CommandStatus = 1,
    CommandRequestStatus = 2,
    CommandExit = 3,
    CommandErase = 4,
    CommandProgram = 5,
    CommandData = 6,
    CommandRequestFile = 7,
    CommandFileData = 8,
    CommandServerVersionRequest = 9,
    CommandServerVersionResponse = 10,
    CommandCrcCalculationRequest = 11,
    CommandCrcCalculationResponse = 12,
    CommandDumpPartitionTable = 13,
    CommandLast
} Commands;

// 2. Define the struct BEFORE declaring any arrays or variables of this type
struct cmdList {
    Commands cmd;
    int (*pfun)(uint8_t*, int); 
    int (*sfunc)(int cmd, char **argum, int len, char *p1);  
};

typedef struct cmdList CmdInfo;

// Forward declarations of functions
int VersionResponse(uint8_t *buf, int len);
int DeviceStatus(uint8_t *buf, int len);
int EraseResponse(uint8_t *buf, int len);
int SendCommandSimple(int cmd, char **argum, int len, char *p1);
int SendCommandVersionRequest(int cmd, char **argum, int len, char *p1);
int SendCommandErase(int cmd, char **argum, int len, char *p1);
int SendCommandRequestFile(int cmd, char **argum, int len, char *p1);
int SendCaculateCRC(int cmd, char **argum, int len, char *p1);
int SendDumpPartition(int cmd, char **argum, int len, char *p1);
int SendCommandProgram(int cmd, char **argum, int len, char *p1);
// 3. Declare the global command list array (definition comes later)
extern CmdInfo g_cmdlist[];

// 64-bit Big-Endian conversion helper
uint64_t htonll_custom(uint64_t val) {
    return (((uint64_t)htonl(val & 0xFFFFFFFF)) << 32) | htonl(val >> 32);
}

// Read helper
// int read_all(int sock_fd, void *buffer) {
	// size_t total_read = 0;
	// uint64_t len_raw ,len ;
    // ssize_t result 
	// result = read(sock_fd, (char *)buffer, 4);
	// total_read += result ;
	// result = read(sock_fd, (char *)buffer + 4 , 4);
	// total_read += result ;
	// result = read(sock_fd, (char *)buffer + 8 , 8);
	// memcpy ( &len_raw, (char *)buffer + 8, 8);
	// total_read += result ;
	// len = htonll_custom (len_raw) ;
	// printf ("%s: len = %d \n",__func__, len);
	// size_t payload_read = 0;
	 // while (payload_read < ) {
         // result = read(sock, (char*)buffer  + 16 +  payload_read, len_raw - payload_read);
        // if (result == 0) return 0; // Connection closed
        // if (result < 0) {
            // if (errno == EINTR) continue;
            // return -1;
        // }
        // total_read += result;
    // }
    
    // return (int)total_read;
// }

// Helper to ensure exact number of bytes are read from the TCP stream
static int read_exact(int sock_fd, void *buffer, size_t n) {
    size_t total_read = 0;
    while (total_read < n) {
        ssize_t result = read(sock_fd, (char *)buffer + total_read, n - total_read);
        if (result == 0) return 0; // Connection closed
        if (result < 0) {
            if (errno == EINTR) continue;
            return -1; // Error
        }
        total_read += result;
    }
    return (int)total_read;
}

int read_for_dump(int sock_fd, void *buffer) {
    // 1. Read the 16-byte header safely (Magic [4] + Cmd [4] + Length [8])
    if (read_exact(sock_fd, buffer, 12) != 12) {
        return -1;
    }

    uint64_t len_raw = 0;
    memcpy(&len_raw, (char *)buffer + 4, 8);
    
    // Convert length from network byte order to host byte order
    uint64_t payload_len = htonll_custom(len_raw);
    printf("%s: payload_len = %lu\n", __func__, payload_len);

    // 2. Read the variable-length payload starting at offset 16
    size_t payload_read = 0;
    while (payload_read < payload_len) {
        size_t bytes_to_read = payload_len - payload_read;
        ssize_t result = read(sock_fd, (char *)buffer + 12 + payload_read, bytes_to_read);
        
        if (result == 0) return 0; // Connection closed
        if (result < 0) {
            if (errno == EINTR) continue;
            return -1; // Error
        }
        payload_read += result;
    }

    return (int)(12 + payload_read);
}


int read_all(int sock_fd, void *buffer) {
    // 1. Read the 16-byte header safely (Magic [4] + Cmd [4] + Length [8])
    if (read_exact(sock_fd, buffer, 16) != 16) {
        return -1;
    }

    uint64_t len_raw = 0;
    memcpy(&len_raw, (char *)buffer + 8, 8);
    
    // Convert length from network byte order to host byte order
    uint64_t payload_len = htonll_custom(len_raw);
    printf("%s: payload_len = %lu\n", __func__, payload_len);

    // 2. Read the variable-length payload starting at offset 16
    size_t payload_read = 0;
    while (payload_read < payload_len) {
        size_t bytes_to_read = payload_len - payload_read;
        ssize_t result = read(sock_fd, (char *)buffer + 16 + payload_read, bytes_to_read);
        
        if (result == 0) return 0; // Connection closed
        if (result < 0) {
            if (errno == EINTR) continue;
            return -1; // Error
        }
        payload_read += result;
    }

    return (int)(16 + payload_read);
}
/*
// int read_all(int sock, void *buffer) {
    // size_t total_read = 0;
    while (total_read < 12 ) {
        // ssize_t result = read(sock, (char*)buffer + total_read, 4);
        if (result == 0) return 0; // Connection closed
        if (result < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        // total_read += 4;
    // }
    // return (int)total_read;
*/

int SendCommandVersionRequest(int cmd, char **argum, int len, char *p1){
	 printf("%s: cmd=%d\n", __func__, cmd);
    uint32_t v1 = htonl(MAGIC_NUMBER);
    uint32_t v2 = htonl(cmd);
    uint64_t v3 = htonll_custom(0);

    memcpy(p1, &v1, 4);
    memcpy(p1 + 4, &v2, 4);
    memcpy(p1 + 8, &v3, 8);

    printf("Sending Command %d...\n", cmd);
    send(sock, p1, 16, 0);

    uint8_t resp[RESP_BUFFER_SIZE] = {0};
    ssize_t read_len = read_all(sock, resp);

    if (read_len > 0) {
        uint32_t magic_val, cmd_val;
        uint64_t len_val;

        memcpy(&magic_val, resp, 4);
        if (ntohl(magic_val) == MAGIC_NUMBER) {
            memcpy(&cmd_val, resp + 4, 4);
            memcpy(&len_val, resp + 8, 8);

            uint32_t resp_cmd = ntohl(cmd_val);
            uint64_t resp_len = htonll_custom(len_val);
            printf("Magic matched! Extracted command: %u length=%lu\n", resp_cmd, resp_len);
			if (resp_cmd == CommandServerVersionResponse ) {
				VersionResponse(resp +16,resp_len);
			}
        }
        return (int)read_len;
    } else {
        printf("Error: Failed to receive expected response.\n");
        return -1;
    }
}

// Generic handler for commands with no payload arguments
int SendCommandSimple(int cmd, char **argum, int len, char *p1) {
    printf("%s: cmd=%d\n", __func__, cmd);
    uint32_t v1 = htonl(MAGIC_NUMBER);
    uint32_t v2 = htonl(cmd);
    uint64_t v3 = htonll_custom(0);

    memcpy(p1, &v1, 4);
    memcpy(p1 + 4, &v2, 4);
    memcpy(p1 + 8, &v3, 8);

    printf("Sending Command %d...\n", cmd);
    send(sock, p1, 16, 0);

    uint8_t resp[RESP_BUFFER_SIZE] = {0};
    ssize_t read_len = read_all(sock, resp);

    if (read_len > 0) {
        uint32_t magic_val, cmd_val;
        uint64_t len_val;

        memcpy(&magic_val, resp, 4);
        if (ntohl(magic_val) == MAGIC_NUMBER) {
            memcpy(&cmd_val, resp + 4, 4);
            memcpy(&len_val, resp + 8, 8);

            uint32_t resp_cmd = ntohl(cmd_val);
            uint64_t resp_len = htonll_custom(len_val);
            printf("Magic matched! Extracted command: %u length=%lu\n", resp_cmd, resp_len);
			if (resp_cmd == CommandStatus ) {
				DeviceStatus(resp +16,resp_len);
			}
        }
        return (int)read_len;
    } else {
        printf("Error: Failed to receive expected response.\n");
        return -1;
    }
}

int SendDumpPartition(int cmd, char **argum, int len, char *p1) {
    printf("%s: cmd=%d\n", __func__, cmd);
    uint32_t v1 = htonl(MAGIC_NUMBER);
    uint32_t v2 = htonl(cmd);

    memcpy(p1, &v1, 4);
    memcpy(p1 + 4, &v2, 4);

    printf("Sending Command %d...\n", cmd);
    send(sock, p1, 8, 0);
    
    uint8_t resp[RESP_BUFFER_SIZE] = {0};
    ssize_t read_len = read_for_dump(sock, resp); // Using your reliable header reader

    if (read_len > 0) {
        uint32_t magic_val;
        uint64_t len_val;

        memcpy(&magic_val, resp, 4);
        if (ntohl(magic_val) == MAGIC_NUMBER) {
            memcpy(&len_val, resp + 4, 8);
            uint64_t resp_len = htonll_custom(len_val);
            printf("Magic matched! Extracted length=%lu\n", resp_len);

            // Dynamically allocate buffer for partition table to prevent buffer overflow
            size_t total_allocated = 4096;
            size_t current_len = 0;
            char *blksize_result = malloc(total_allocated);
            if (blksize_result == NULL) {
                perror("Failed to allocate memory for partition dump");
                return -1;
            }
            blksize_result[0] = '\0';

            int finish = 0;
            while (!finish) {
                uint8_t buffer_len_raw[8] = {0};
                
                // Safely read exactly 8 bytes for the upcoming chunk length
                if (read_exact(sock, buffer_len_raw, 8) != 8) {
                    printf("Error reading chunk length\n");
                    break;
                }

                uint64_t len_raw = 0;
                memcpy(&len_raw, buffer_len_raw, 8);
                len_raw = htonll_custom(len_raw); // Convert binary U64 from network order
                
                printf("length = %lu\n", len_raw);

                if (len_raw == 0 || len_raw > 65536) {
                    printf("Invalid chunk length received: %lu\n", len_raw);
                    break;
                }

                char *buffer = malloc(len_raw + 1);
                if (buffer == NULL) break;
                memset(buffer, 0, len_raw + 1);

                // Safely read exact chunk data
                if (read_exact(sock, buffer, len_raw) != (int)len_raw) {
                    printf("Error reading chunk data\n");
                    free(buffer);
                    break;
                }

                // FIX: Server sends "Finish\n" (Capital F)
                if (strstr(buffer, "Finish\n") != NULL) {
                    finish = 1;
                    printf("Stop to receive dump message\n");
                    free(buffer);
                    break;
                } 

                // Resize dynamic buffer if needed
                if (current_len + len_raw >= total_allocated) {
                    total_allocated *= 2;
                    char *temp = realloc(blksize_result, total_allocated);
                    if (temp == NULL) {
                        perror("Failed to reallocate memory");
                        free(buffer);
                        break;
                    }
                    blksize_result = temp;
                }

                strcat(blksize_result, buffer);
                current_len += len_raw;
                free(buffer);
            }

            printf("\n--- Partition Dump Result ---\n%s\n", blksize_result);
            free(blksize_result);
        }
        return (int)read_len;
    } else {
        printf("Error: Failed to receive expected response.\n");
        return -1;
    }
}

int SendCommandErase(int cmd, char **argum, int len, char *p1) {
    printf("%s: len=%d\n", __func__, len);
    
    if (len < 3 || argum == NULL || argum[0] == NULL || argum[1] == NULL || argum[2] == NULL) {
        printf("Error: Missing arguments for CRC calculation (requires offset, file_length, path).\n");
        return -1;
    }

    uint32_t v1 = htonl(MAGIC_NUMBER);
    uint32_t v2 = htonl(cmd);
    
    // Safely parse 64-bit values using strtoull
    uint64_t offset = htonll_custom(strtoull(argum[0], NULL, 0));
    uint64_t file_length = htonll_custom(strtoull(argum[1], NULL, 0));
    
    char path[1024] = {0};
    snprintf(path, sizeof(path), "%s", argum[2]);
    size_t path_len = strlen(path);

    uint64_t v3 = htonll_custom(sizeof(offset) + sizeof(file_length) + path_len);
    
    memcpy(p1, &v1, 4);
    memcpy(p1 + 4, &v2, 4);
    memcpy(p1 + 8, &v3, 8);
    memcpy(p1 + 16, &offset, 8);
    memcpy(p1 + 24, &file_length, 8);
    memcpy(p1 + 32, path, path_len);
    
    size_t total_packet_len = 32 + path_len;
    printf("Sending Command %d (payload len: %lu)...\n", cmd, total_packet_len);
    send(sock, p1, total_packet_len, 0);

    uint8_t resp[RESP_BUFFER_SIZE] = {0};
    int status = 1; // Initialize to non-zero so the loop runs
    
    while (status != 0) {
		// memcpy (resp, 0 ,RESP_BUFFER_SIZE );
        ssize_t read_len = read_all(sock, resp);

        if (read_len > 0) {
            uint32_t magic_val, cmd_val, status_val, percentage_val;
            uint64_t len_val;

            memcpy(&magic_val, resp, 4);
            if (ntohl(magic_val) == MAGIC_NUMBER) {
                memcpy(&cmd_val, resp + 4, 4);
                memcpy(&len_val, resp + 8, 8);
                memcpy(&status_val, resp + 16, 4);
                memcpy(&percentage_val, resp + 20, 4);
				printf ("read_len =%lu\n",read_len);
                uint32_t resp_cmd = ntohl(cmd_val);
                uint64_t resp_len = htonll_custom(len_val);
                printf("Magic matched! Extracted command: %u length=%lu\n", resp_cmd, resp_len);

            

                status = (int)ntohl(status_val);
                uint32_t percentage = ntohl(percentage_val);

                if (status == 1) {
                    printf("Erase Start ... \n");
                }  else if (status == 0) {
                    printf("Erase Successfully\n");
                    break;
                } else {
                    printf("Got Something Wrong (status: %d)\n", status);
                    break;
                }
            }
        } else {
            printf("Error: Failed to read response or connection closed.\n");
            status = -1;
            break;
        }
    }
    return status;
}

void post_RequestCmd(char *path, char *res) {
    if (strstr(path, "/mmcblk0/size") != NULL) {
        g_sectorsize = atoi(res);
    } 
    else if (strstr(path, "/ro") != NULL) {
        // Safely create and write to TEMP_ZEROFILE
        FILE *fp = fopen(TEMP_ZEROFILE, "w");
        if (fp != NULL) {
            fwrite("0\n", 2, 1, fp);
            fclose(fp);
        } else {
            perror("Failed to create TEMP_ZEROFILE");
            return;
        }

        int result = atoi(res);
        if (result) {
            char p1[2048] = {0};
            // Correct compound literal syntax for array list
            char *array_list[] = { "0", "1", "0", "0", path, TEMP_ZEROFILE };
            
            SendCommandProgram(CommandProgram, array_list, 6, p1);
            printf("Executed command for read-only partition override: %d, path=%s\n", CommandProgram,path);
        }
    }
}


int SendCommandRequestFile(int cmd, char **argum, int len, char *p1) {
    printf("%s: len=%d\n", __func__, len);
    
    if (len < 1 || argum == NULL || argum[0] == NULL) {
        printf("Error: Missing arguments for RequestFile (requires file path).\n");
        return -1;
    }

    uint32_t v1 = htonl(MAGIC_NUMBER);
    uint32_t v2 = htonl(cmd);
    
    char path[1024] = {0};
    snprintf(path, sizeof(path), "%s", argum[0]);
    size_t path_len = strlen(path);

    uint64_t v3 = htonll_custom(path_len);
    
    memcpy(p1, &v1, 4);
    memcpy(p1 + 4, &v2, 4);
    memcpy(p1 + 8, &v3, 8);
    memcpy(p1 + 16, path, path_len);
    
    // FIX: Total packet length is 16 bytes header + path length
    size_t total_packet_len = 16 + path_len;
    printf("Sending Command %d (payload len: %lu)...\n", cmd, total_packet_len);
    send(sock, p1, total_packet_len, 0);

    uint8_t resp[RESP_BUFFER_SIZE] = {0};
    int status = 1; 
    
    // Safety timeout or retry counter to prevent infinite freezing
    int retry_count = 0;
    const int max_retries = 3; 
	char res[1024]={0};
    while (status != 0 && retry_count < max_retries) {
        ssize_t read_len = read_all(sock, resp);

        if (read_len > 0) {
            uint32_t magic_val, cmd_val;
            uint64_t len_val;

            memcpy(&magic_val, resp, 4);
            if (ntohl(magic_val) == MAGIC_NUMBER) {
                memcpy(&cmd_val, resp + 4, 4);
                memcpy(&len_val, resp + 8, 8);
                
                printf("read_len = %ld\n", read_len);
                uint32_t resp_cmd = ntohl(cmd_val);
                uint64_t resp_len = htonll_custom(len_val);
                printf("Magic matched! Extracted command: %u length=%lu\n", resp_cmd, resp_len);

                if (resp_cmd != CommandFileData) {
                    printf("Not expected cmd = %u (expected %d)\n", resp_cmd, CommandFileData);
                    // Do not break immediately if server sends interim status, 
                    // but if it's an error response, break out:
                    break;
                }

                // Ensure safety bounds before printing text payload
                if (resp_len < RESP_BUFFER_SIZE - 16) {
                    resp[16 + resp_len] = '\0'; // Ensure null-termination
                } else {
                    resp[RESP_BUFFER_SIZE - 1] = '\0';
                }
				memcpy(res,resp+16,resp_len);
                printf("File Content:\n%s\n", res );
                status = 0; // Success, exit loop
                break;
            } else {
                printf("Error: Magic number mismatch in response!\n");
                break;
            }
        } else {
            printf("Error: Failed to read response or connection closed.\n");
            retry_count++;
            sleep(1); // Give server a second to respond if busy
        }
    }

    if (retry_count >= max_retries) {
        printf("Error: Timeout waiting for response from server.\n");
        return -1;
    } else {
		post_RequestCmd(path, res );
		
	}

    return status;
}

int SendData(char *buf, uint64_t len) {
    uint32_t v1 = htonl(MAGIC_NUMBER);
    uint32_t v2 = htonl(CommandData);
    uint64_t v3 = htonll_custom(len);  
    
    char *p1 = (char *)malloc(len + 16);
    if (p1 == NULL) {
        perror("Failed to allocate memory for SendData");
        return -1;
    }
    
    memcpy(p1, &v1, 4);
    memcpy(p1 + 4, &v2, 4);
    memcpy(p1 + 8, &v3, 8);
    memcpy(p1 + 16, buf, len);
    
    size_t total_packet_len = 16 + len;
    printf("Sending CommandData (payload len: %lu)...\n", total_packet_len);
    send(sock, p1, total_packet_len, 0);
    
    free(p1); // Prevent memory leak
    return (int)total_packet_len;
}

int SendCommandProgram(int cmd, char **argum, int len, char *p1) {
    printf("%s: len=%d\n", __func__, len);
  
	if (len < 6  ) {
        printf("Error: Missing arguments for CommandProgram (requires offset, file_length, flag, crc, dst_path, src_path).\n");
        return -1;
    }
    uint32_t v1 = htonl(MAGIC_NUMBER);
    uint32_t v2 = htonl(cmd);
    uint64_t offset = htonll_custom(strtoull(argum[0], NULL, 0));
    uint64_t file_length = htonll_custom(strtoull(argum[1], NULL, 0));
    uint32_t flag = htonl(atoi(argum[2]));
    
    // Parse hex string CRC correctly
    uint32_t crc = htonl((uint32_t)strtoul(argum[3], NULL, 16));
    
    char dst_path[1024] = {0};
    snprintf(dst_path, sizeof(dst_path), "%s", argum[4]);
    size_t dst_path_len = strlen(dst_path);

    char src_path[1024] = {0};
    snprintf(src_path, sizeof(src_path), "%s", argum[5]);
    
    
    uint64_t v3 = htonll_custom(sizeof(offset) + sizeof(file_length) + sizeof(flag) + sizeof(crc) + dst_path_len);
    
    memcpy(p1, &v1, 4);
    memcpy(p1 + 4, &v2, 4);
    memcpy(p1 + 8, &v3, 8);
    memcpy(p1 + 16, &offset, 8);
    memcpy(p1 + 24, &file_length, 8);
    memcpy(p1 + 32, &flag, 4);
    memcpy(p1 + 36, &crc, 4);
    memcpy(p1 + 40, dst_path, dst_path_len);
    
    size_t total_packet_len = 40 + dst_path_len;
    printf("Sending Command %d (payload len: %lu)...\n", cmd, total_packet_len);
    send(sock, p1, total_packet_len, 0);

    uint8_t resp[RESP_BUFFER_SIZE] = {0};
   
    int first_ready = 0;
    int status = -1; 
    
   
    ssize_t read_len = read_all(sock, resp);

    if (read_len > 0) {
        uint32_t magic_val, cmd_val, status_val;
        uint64_t len_val;

        memcpy(&magic_val, resp, 4);
        if (ntohl(magic_val) == MAGIC_NUMBER) {
            memcpy(&cmd_val, resp + 4, 4);
            memcpy(&len_val, resp + 8, 8);
            memcpy(&status_val, resp + 16, 4);
     
            printf("read_len = %ld\n", read_len);
            uint32_t resp_cmd = ntohl(cmd_val);
            uint64_t resp_len = htonll_custom(len_val);
            printf("Magic matched! Extracted command: %u length=%lu\n", resp_cmd, resp_len);

            status = (int)ntohl(status_val);

          /*  if (status == 0) {
                if (first_ready == 0) {
                    first_ready = 1;
               
            } */
			if (1)//if (first_ready)
			{
				
                printf("Progressing ... \n");
                FILE *fp = fopen(src_path, "r");
                if (fp == NULL) {
                    perror("Failed to open source file");
                   	return -1;
                }
                
                char buffer[PROGRAMBUFFER_SIZE] = {0};
                int total_sent = 0;
                size_t bytes_read = 0;
                
                // Corrected fread usage to read actual bytes
                while ((bytes_read = fread(buffer, 1, PROGRAMBUFFER_SIZE, fp)) > 0) {
                    int n1 = SendData(buffer, bytes_read);
                    total_sent += (int)bytes_read;
                    printf("%s sent %d byte(s) data (total: %d)\n", src_path, n1, total_sent);
                }

                fclose(fp);
                printf("total_sent = %d\n", total_sent);
            }

			/*else if (status == 2) {
                printf("StatusAwaitingMoreData\n");
            } else if (status == 1 && first_ready) {
                printf("Progressing ... \n");
                FILE *fp = fopen(src_path, "r");
                if (fp == NULL) {
                    perror("Failed to open source file");
                    break;
                }
                
                char buffer[PROGRAMBUFFER_SIZE] = {0};
                int total_sent = 0;
                size_t bytes_read = 0;
                
                // Corrected fread usage to read actual bytes
                while ((bytes_read = fread(buffer, 1, PROGRAMBUFFER_SIZE, fp)) > 0) {
                    int n1 = SendData(buffer, bytes_read);
                    total_sent += (int)bytes_read;
                    printf("%s sent %d byte(s) data (total: %d)\n", src_path, n1, total_sent);
                }

                fclose(fp);
                printf("total_sent = %d\n", total_sent);
            } else {
                printf("Got Something Wrong (status: %d)\n", status);
                break;
            }*/
        }
    } else {
        printf("Error: Failed to read response or connection closed.\n");
        status = -1;
        
    }
    
	
    return status;
}

int SendCaculateCRC(int cmd, char **argum, int len, char *p1) {
    printf("%s: len=%d\n", __func__, len);
    
    if (len < 3 || argum == NULL || argum[0] == NULL || argum[1] == NULL || argum[2] == NULL) {
        printf("Error: Missing arguments for CRC calculation (requires offset, file_length, path).\n");
        return -1;
    }

    uint32_t v1 = htonl(MAGIC_NUMBER);
    uint32_t v2 = htonl(cmd);
    
    // Safely parse 64-bit values using strtoull
    uint64_t offset = htonll_custom(strtoull(argum[0], NULL, 0));
    uint64_t file_length = htonll_custom(strtoull(argum[1], NULL, 0));
    
    char path[1024] = {0};
    snprintf(path, sizeof(path), "%s", argum[2]);
    size_t path_len = strlen(path);

    uint64_t v3 = htonll_custom(sizeof(offset) + sizeof(file_length) + path_len);
    
    memcpy(p1, &v1, 4);
    memcpy(p1 + 4, &v2, 4);
    memcpy(p1 + 8, &v3, 8);
    memcpy(p1 + 16, &offset, 8);
    memcpy(p1 + 24, &file_length, 8);
    memcpy(p1 + 32, path, path_len);
    
    size_t total_packet_len = 32 + path_len;
    printf("Sending Command %d (payload len: %lu)...\n", cmd, total_packet_len);
    send(sock, p1, total_packet_len, 0);

    uint8_t resp[RESP_BUFFER_SIZE] = {0};
    int status = 1; // Initialize to non-zero so the loop runs
    
    while (status != 0) {
		// memcpy (resp, 0 ,RESP_BUFFER_SIZE );
        ssize_t read_len = read_all(sock, resp);

        if (read_len > 0) {
            uint32_t magic_val, cmd_val, status_val, percentage_val;
            uint64_t len_val;

            memcpy(&magic_val, resp, 4);
            if (ntohl(magic_val) == MAGIC_NUMBER) {
                memcpy(&cmd_val, resp + 4, 4);
                memcpy(&len_val, resp + 8, 8);
                memcpy(&status_val, resp + 16, 4);
                memcpy(&percentage_val, resp + 20, 4);
				printf ("read_len =%lu\n",read_len);
                uint32_t resp_cmd = ntohl(cmd_val);
                uint64_t resp_len = htonll_custom(len_val);
                printf("Magic matched! Extracted command: %u length=%lu\n", resp_cmd, resp_len);

                if (resp_cmd != CommandCrcCalculationResponse) {
                    printf("Not expected cmd = %u\n", resp_cmd);
                    break;
                }

                status = (int)ntohl(status_val);
                uint32_t percentage = ntohl(percentage_val);

                if (status == 1) {
                    printf("Percentage = %u %%\n", percentage);
                } else if (status == 3) {
                    printf("Response Failed\n");
                    break;
                } else if (status == 0) {
                    printf("Path = %s, CRC = %X\n", path, percentage);
                    break;
                } else {
                    printf("Got Something Wrong (status: %d)\n", status);
                    break;
                }
            }
        } else {
            printf("Error: Failed to read response or connection closed.\n");
            status = -1;
            break;
        }
    }
    return status;
}

int VersionResponse(uint8_t *buf, int len) {
    printf("%s: len=%d\n", __func__, len);
    int major, minor, build;
    uint32_t val; 

    memcpy(&val, buf, 4);       major = (int)ntohl(val);
    memcpy(&val, buf + 4, 4);   minor = (int)ntohl(val);
    memcpy(&val, buf + 8, 4);   build = (int)ntohl(val);
    printf("version: %d.%d.%d\n", major, minor, build);

    if (len > 12) {
        char date_str[1024] = {0};
        memcpy(date_str, buf + 12, len - 12);
        printf("date: %s\n", date_str);
    }
    return 0;
}

int DeviceStatus(uint8_t *buf, int len) {
    uint32_t status, val;
    memcpy(&val, buf, 4);
    status = ntohl(val);
    printf("Device Status: %u\n", status);
    return (int)status;
}

int EraseResponse(uint8_t *buf, int len) {
    printf("%s: Erase response received, len=%d\n", __func__, len);
    return 0;
}

// 4. Fully define the command array since struct type is complete

CmdInfo g_cmdlist[CommandLast] = {
    [CommandInvalid]               = { CommandInvalid, NULL, NULL },
    [CommandRequestStatus]         = { CommandRequestStatus, DeviceStatus, SendCommandSimple },
    [CommandExit]                  = { CommandExit, NULL, SendCommandSimple },
    [CommandErase]                 = { CommandErase, EraseResponse, SendCommandErase },
    [CommandProgram]               = { CommandProgram, NULL, SendCommandProgram },
    [CommandRequestFile]           = { CommandRequestFile, NULL, SendCommandRequestFile },
    [CommandServerVersionRequest]  = { CommandServerVersionRequest, VersionResponse, SendCommandVersionRequest },
    [CommandCrcCalculationRequest] = { CommandCrcCalculationRequest, NULL, SendCaculateCRC },
    [CommandDumpPartitionTable]    = { CommandDumpPartitionTable, NULL, SendDumpPartition }
};

#ifdef SUPPORT_LOG_SERVER
void* server_thread_func(void* arg) {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int opt = 1;
    socklen_t addrlen = sizeof(address);

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("Server socket failed");
        pthread_exit(NULL);
    }

    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt));

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(4998);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Server bind failed on port 4998");
        close(server_fd);
        pthread_exit(NULL);
    }

    if (listen(server_fd, 10) < 0) {
        perror("Server listen failed");
        close(server_fd);
        pthread_exit(NULL);
    }

    printf("[Server Thread] Listening on port 4998...\n");

    while (1) {
        new_socket = accept(server_fd, (struct sockaddr *)&address, &addrlen);
        if (new_socket < 0) continue;

        uint8_t recv_buffer[1024] = {0};
        int valread = read(new_socket, recv_buffer, sizeof(recv_buffer) - 1);
        if (valread > 0) {
            printf("[Server Thread] Message received: %s\n", recv_buffer);
        }
        close(new_socket);
    }
    close(server_fd);
    return NULL;
}
#endif
#if 0
int main(int argc, char* argv[]) {
#ifdef SUPPORT_LOG_SERVER
    pthread_t server_thread;
    if (pthread_create(&server_thread, NULL, server_thread_func, NULL) != 0) {
        perror("Failed to create server thread");
        return -1;
    }
    usleep(100000);
#endif

    struct sockaddr_in serv_addr;
    int cmd = -1, opt;
    char *ip = NULL;

    while ((opt = getopt(argc, argv, "f:i:")) != -1) {
        switch (opt) {
            case 'i':
                ip = optarg;
                break;
            case 'f':
                cmd = atoi(optarg);
                break;
            default:
                exit(1);
        }
    }

    if (ip == NULL) {
        printf("NO IP provided (-i <ip>)\n");
        exit(127);
    }

    if (cmd < 0 || cmd >= CommandLast) {
        printf("No valid command provided (-f <cmd>)\n");
        exit(127);
    }

    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) return -1;
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(4999);
    inet_pton(AF_INET, ip, &serv_addr.sin_addr);

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("Connection Failed");
        close(sock);
        return -1;
    }

    char **string_array = NULL;
	int arr_len = 0;
	
	if (optind < argc) {
		arr_len = argc - optind;
		string_array = &argv[optind];
		printf("\nRemaining Positional Arguments:\n");
		for (int i = 0; i < arr_len; i++) {
			printf("  arg[%d] = %s\n", i, string_array[i]);
		}
	}
	

    char p1[2048] = {0};
    printf("cmd = %d\n", cmd);
    if (g_cmdlist[cmd].sfunc != NULL) {
        int p_len = g_cmdlist[cmd].sfunc(cmd, string_array, arr_len, p1);
        printf("p_len = %d\n", p_len);
    }
	else {
        printf("Error: No send function (sfunc) registered for command %d\n", cmd);
    }
    close(sock);

#ifdef SUPPORT_LOG_SERVER
    sleep(3);
    pthread_cancel(server_thread);
    pthread_join(server_thread, NULL);
#endif

    return 0;
}
#else 

struct procedure {
	   int cmd;
	   char **argv;
	   int argc;
   };

void populate_file_sizes(struct procedure *procedures, int num_procedures) {
    for (int i = 0; i < num_procedures; i++) {
        // Check if the procedure is CommandProgram and has a source file at index 5
        if (procedures[i].cmd == CommandProgram && procedures[i].argc >= 6 && procedures[i].argv != NULL) {
            char *src_filepath = procedures[i].argv[5];
            struct stat s;
            
            if (stat(src_filepath, &s) == 0) {
                // Allocate memory for the file size string
                char *size_str = malloc(32);
                if (size_str != NULL) {
                    snprintf(size_str, 32, "%lld", (long long)s.st_size);
                    procedures[i].argv[1] = size_str; // Update the second argument with real size
                    printf("Updated size for '%s' -> %s bytes\n", src_filepath, size_str);
                }
            } else {
                printf("Warning: Could not access file '%s' (keeping default size: %s)\n", 
                       src_filepath, procedures[i].argv[1]);
            }
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Usage: %s <server_ip>\n", argv[0]);
        return -1;
    }

    char *ip = argv[1];
    struct sockaddr_in serv_addr;
    
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) return -1;
    
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(4999);
    inet_pton(AF_INET, ip, &serv_addr.sin_addr);

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("Connection Failed");
        close(sock);
        return -1;
    }

    // Define the sequence of test procedures using compound literals for arguments
   

    struct procedure procedures[] = {
        { CommandRequestStatus, NULL, 0 },
        { CommandServerVersionRequest, NULL, 0 },
       	{ CommandDumpPartitionTable, NULL, 0 },
        { CommandRequestFile, (char *[]){ "/sys/class/mmc_host/mmc0/mmc0:0001/block/mmcblk0/size" }, 1 },
        { CommandRequestFile, (char *[]){ "/sys/block/mmcblk0boot0/force_ro" }, 1 },
        { CommandRequestFile, (char *[]){ " /sys/block/mmcblk0/force_ro" }, 1 },
        { CommandRequestFile, (char *[]){ "/sys/class/mmc_host/mmc0/mmc0:0001/block/mmcblk0/mmcblk0boot0/ro_lock_until_next_power_on" }, 1 },
        { CommandErase,       (char *[]){ "6477914112", "2112020480", "/dev/mmcblk0" }, 3 },
        /*{ CommandProgram,     (char *[]){ "0", "8192", "0", "0", "/dev/mmcblk0boot0", "bst" }, 6 },
        { CommandProgram,     (char *[]){ "105678", "141056", "0", "0", "/dev/mmcblk0", "bl2" }, 6 },
        { CommandProgram,     (char *[]){ "2105344", "682048", "0", "0", "/dev/mmcblk0", "fip" }, 6 },
        { CommandProgram,     (char *[]){ "5120000", "4352", "0", "0", "/dev/mmcblk0", "env" }, 6 },
        { CommandProgram,     (char *[]){ "6168576", "16140808", "0", "0", "/dev/mmcblk0", "pri" }, 6 },
        { CommandProgram,     (char *[]){ "274604032", "451453184", "0", "0", "/dev/mmcblk0", "lnx" }, 6 },
        { CommandProgram,     (char *[]){ "4202496", "131456", "0", "0", "/dev/mmcblk0", "dtb" }, 6 },*/
        { CommandProgram,     (char *[]){ "0", "0", "0", "0", "/dev/mmcblk0boot0", "bst" }, 6 },
        { CommandProgram,     (char *[]){ "105678", "0", "0", "0", "/dev/mmcblk0", "bl2" }, 6 },
        { CommandProgram,     (char *[]){ "2105344", "0", "0", "0", "/dev/mmcblk0", "fip" }, 6 },
        { CommandProgram,     (char *[]){ "5120000", "0", "0", "0", "/dev/mmcblk0", "env" }, 6 },
        { CommandProgram,     (char *[]){ "6168576", "0", "0", "0", "/dev/mmcblk0", "pri" }, 6 },
		 { CommandProgram,     (char *[]){ "4202496", "0", "0", "0", "/dev/mmcblk0", "dtb" }, 6 },
        
		{ CommandProgram,     (char *[]){ "1885216768", "0", "0", "0", "/dev/mmcblk0", "lnx" }, 6 },
       
        {CommandExit, NULL,0}
    };

    int num_procedures = sizeof(procedures) / sizeof(procedures[0]);
	populate_file_sizes(procedures, num_procedures);
    for (int i = 0; i < num_procedures; i++) {
        char **string_array = procedures[i].argv;
        int arr_len = procedures[i].argc;
        int cmd = procedures[i].cmd;
        
        char p1[2048] = {0};
        printf("\n--- Executing Command ID: %d ---\n", cmd);
        
        if (cmd >= 0 && cmd < CommandLast) {
            if (g_cmdlist[cmd].sfunc != NULL) {
                int p_len = g_cmdlist[cmd].sfunc(cmd, string_array, arr_len, p1);
                printf("p_len = %d\n", p_len);
            } else {
                printf("Error: No send function (sfunc) registered for command %d\n", cmd);
            }
        } else {
            printf("Error: Invalid command index %d\n", cmd);
        }
		sleep(1);
    }
    
    close(sock);
    return 0;
}

#endif 
