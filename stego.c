#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Terminal styling macros for color-coding text in the console */
#define RESET   "\033[0m"
#define YELLOW  "\033[33m"
#define CYAN    "\033[36m"

/* Identifier tag used during decoding to verify if the image contains hidden data */
#define SECRET_TAG "$$"       
#define MAX_EXTN 4

/* Type definition for cleaner code readability */
typedef unsigned int uint;

/* Result status enumeration to handle success and failure flows cleanly */
typedef enum {
    SUCCESS,
    FAILURE
} Result;

/* Program mode enumeration to distinguish between encoding and decoding tasks */
typedef enum {
    OP_ENCODE,
    OP_DECODE,
    OP_ERROR
} OpMode;

/* Structure for holding all encoding configurations, file pointers, and metadata */
typedef struct {
    char *src_img_name;           /* Source BMP image filename */
    FILE *src_fptr;               /* File pointer for source BMP image */
    uint img_capacity;            /* Maximum data capacity of the image in bits */
    uint bpp;                     /* Bits per pixel */

    char *sec_file_name;          /* Secret text file filename */
    FILE *sec_fptr;               /* File pointer for secret text file */
    char sec_extn[MAX_EXTN];      /* Secret file extension (e.g., .txt) */
    int sec_size;                 /* Size of the secret text file in bytes */

    char *out_img_name;           /* Output stego image filename */
    FILE *out_fptr;               /* File pointer for output stego image */
} EncData;

/* Structure for holding all decoding configurations, file pointers, and metadata */
typedef struct {
    char *img_name;               /* Stego BMP image filename to read from */
    FILE *img_fptr;               /* File pointer for stego image */
    char *dest_prefix;            /* Base prefix name for the recovered output file */
    FILE *dest_fptr;              /* File pointer for the recovered output file */
    int extn_len;                 /* Length of the recovered file extension */
    int data_size;                /* Size of the recovered secret data */
} DecData;

/* Function prototypes for modular architecture */
OpMode get_operation(char *args[]);
Result validate_encode_arguments(char *args[], EncData *data);
Result validate_decode_arguments(char *args[], DecData *data);
Result start_encoding(EncData *data);
Result open_all_files(EncData *data);
uint get_bmp_size(FILE *fptr);
uint get_size_of_file(FILE *fptr);
Result verify_capacity(EncData *data);
Result backup_bmp_header(FILE *src, FILE *dest);
Result embed_tag(char *tag, EncData *data);
Result embed_extn_size(int size, EncData *data);
Result embed_extn(char *extn, EncData *data);
Result embed_file_size(int size, EncData *data);
Result embed_file_content(EncData *data);
Result embed_data_block(char *data, int size, FILE *src, FILE *dest);
Result embed_byte_lsb(char ch, char *buffer);
Result embed_int_lsb(int val, char *buffer);
Result copy_rest_pixels(FILE *src, FILE *dest);

Result start_decoding(DecData *data);
Result open_decode_file(DecData *data);
Result jump_bmp_header(DecData *data);
Result extract_tag(DecData *data);
Result extract_extn_size(DecData *data);
Result extract_extn(DecData *data);
Result extract_file_size(DecData *data);
Result extract_file_content(DecData *data);
char extract_byte_lsb(char *buffer);
int extract_int_lsb(char *buffer);

/* Main entry point of the application */
int main(int argc, char *argv[]) {
    EncData enc;
    DecData dec;

    /* Check if the minimum required command-line arguments are provided */
    if (argc < 2) {
        printf("Usage for Encoding: %s -e <bmp_file> <txt_file> [output_file]\n", argv[0]);
        printf("Usage for Decoding: %s -d <bmp_file> [output_prefix]\n", argv[0]);
        return 0;
    }

    /* Determine whether the user wants to execute encoding or decoding */
    OpMode mode = get_operation(argv);

    if (mode == OP_ENCODE) {
        /* Validate total argument count for encoding */
        if (argc < 4 || argc > 5) {
            printf("Error: Invalid arguments for encoding.\n");
            return 1;
        }
        
        /* Styled header UI */
        printf(CYAN "\n┌──────────────────────────────────────────────┐\n" RESET);
        printf(CYAN "│          ENCODING PROCESS SELECTED           │\n" RESET);
        printf(CYAN "└──────────────────────────────────────────────┘\n\n" RESET);

        /* Validate files and trigger encoding sequence */
        if (validate_encode_arguments(argv, &enc) == SUCCESS) {
            if (start_encoding(&enc) == SUCCESS) {
                printf("---------- Encoding finished successfully ----------\n");
            } else {
                printf("Error: Encoding process failed.\n");
            }
        }
    } 
    else if (mode == OP_DECODE) {
        /* Validate total argument count for decoding */
        if (argc < 3 || argc > 4) {
            printf("Error: Invalid arguments for decoding.\n");
            return 1;
        }
        
        /* Styled header UI */
        printf(CYAN "\n┌──────────────────────────────────────────────┐\n" RESET);
        printf(CYAN "│          DECODING PROCESS SELECTED           │\n" RESET);
        printf(CYAN "└──────────────────────────────────────────────┘\n\n" RESET);

        /* Validate files and trigger decoding sequence */
        if (validate_decode_arguments(argv, &dec) == SUCCESS) {
            if (start_decoding(&dec) == SUCCESS) {
                printf("---------- Decoding finished successfully ----------\n");
            } else {
                printf("Error: Decoding process failed.\n");
            }
        }
    } else {
        printf("Error: Unsupported operation flag provided.\n");
    }

    return 0;
}

/* Function to check the command-line flag (-e or -d) */
OpMode get_operation(char *args[]) {
    if (strcmp(args[1], "-e") == 0)
        return OP_ENCODE;
    else if (strcmp(args[1], "-d") == 0)
        return OP_DECODE;
    else
        return OP_ERROR;
}

/* Function to validate image and text file extensions for encoding */
Result validate_encode_arguments(char *args[], EncData *data) {
    /* Verify source image extension is .bmp */
    char *ptr = strstr(args[2], ".bmp");
    if (ptr == NULL || strcmp(ptr, ".bmp") != 0) {
        printf("Error: Source image must be a .bmp file.\n");
        return FAILURE;
    }
    data->src_img_name = args[2];

    /* Verify secret file extension is .txt */
    char *sec = strstr(args[3], ".txt");
    if (sec == NULL || strcmp(sec, ".txt") != 0) {
        printf("Error: Secret file must be a .txt file.\n");
        return FAILURE;
    }
    data->sec_file_name = args[3];
    strcpy(data->sec_extn, sec);

    /* Assign default output stego image name if not supplied */
    if (args[4] == NULL) {
        printf("Info: Output name not specified. Defaulting to stego_out.bmp\n");
        data->out_img_name = "stego_out.bmp";
    } else {
        if (strstr(args[4], ".bmp") == NULL) {
            printf("Error: Output file must have .bmp extension.\n");
            return FAILURE;
        }
        data->out_img_name = args[4];
    }
    printf("Arguments validated successfully.\n\n");
    return SUCCESS;
}

/* Function to validate stego image file format for decoding */
Result validate_decode_arguments(char *args[], DecData *data) {
    char *ptr = strstr(args[2], ".bmp");
    if (ptr == NULL || strcmp(ptr, ".bmp") != 0) {
        printf("Error: Input file must be a .bmp file.\n");
        return FAILURE;
    }
    data->img_name = args[2];

    /* Set default output prefix if custom name is absent */
    if (args[3] == NULL) {
        printf("Info: Output prefix not specified. Defaulting to 'recovered'\n");
        data->dest_prefix = "recovered";
    } else {
        data->dest_prefix = args[3];
    }
    printf("Arguments validated successfully.\n\n");
    return SUCCESS;
}

/* Main orchestration function for executing all encoding steps sequentially */
Result start_encoding(EncData *data) {
    if (open_all_files(data) == SUCCESS) {
        printf("Info: All files opened successfully.\n");
        printf(YELLOW "\n---------- Encoding Procedure Initiated ----------\n\n" RESET);
        
        /* Check if the image has enough pixel capacity to hold all secret data */
        if (verify_capacity(data) == SUCCESS) {
            printf("Info: Capacity check passed.\n");
            
            /* Copy the 54-byte standard BMP header from source to destination */
            if (backup_bmp_header(data->src_fptr, data->out_fptr) == SUCCESS) {
                printf("Info: Header copied.\n");
                
                /* Encode the magic string tag into the image */
                if (embed_tag(SECRET_TAG, data) == SUCCESS) {
                    printf("Info: Encoded magic string.\n");
                    
                    /* Encode the length size of the file extension */
                    if (embed_extn_size(strlen(data->sec_extn), data) == SUCCESS) {
                        printf("Info: Encoded file extension size.\n");
                        
                        /* Encode the actual file extension string (.txt) */
                        if (embed_extn(data->sec_extn, data) == SUCCESS) {
                            printf("Info: Encoded file extension.\n");
                            
                            /* Encode the numerical size of the secret file */
                            if (embed_file_size(data->sec_size, data) == SUCCESS) {
                                printf("Info: Encoded file size.\n");
                                
                                /* Encode the actual payload bytes of the secret file */
                                if (embed_file_content(data) == SUCCESS) {
                                    printf("Info: Encoded file content.\n");
                                    
                                    /* Copy the rest of the unmodified image bytes */
                                    if (copy_rest_pixels(data->src_fptr, data->out_fptr) == SUCCESS) {
                                        printf("Info: Remaining pixels copied.\n");
                                        fclose(data->src_fptr);
                                        fclose(data->sec_fptr);
                                        fclose(data->out_fptr);
                                        return SUCCESS;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return FAILURE;
}

/* Function to safely open source image, secret file, and destination image */
Result open_all_files(EncData *data) {
    data->src_fptr = fopen(data->src_img_name, "rb");
    if (data->src_fptr == NULL) {
        perror("fopen source image");
        return FAILURE;
    }

    data->sec_fptr = fopen(data->sec_file_name, "r");
    if (data->sec_fptr == NULL) {
        perror("fopen secret file");
        return FAILURE;
    }

    data->out_fptr = fopen(data->out_img_name, "wb");
    if (data->out_fptr == NULL) {
        perror("fopen output image");
        return FAILURE;
    }
    return SUCCESS;
}

/* Extract width and height dimensions from BMP header offsets (18 bytes) */
uint get_bmp_size(FILE *fptr) {
    uint w, h;
    fseek(fptr, 18, SEEK_SET);
    fread(&w, sizeof(int), 1, fptr);
    fread(&h, sizeof(int), 1, fptr);
    return w * h * 3; /* Returns total pixel byte count (3 bytes per RGB pixel) */
}

/* Utility function to determine total byte length of secret file */
uint get_size_of_file(FILE *fptr) {
    if (fptr == NULL) return 0;
    fseek(fptr, 0, SEEK_END);
    uint sz = ftell(fptr);
    rewind(fptr);
    return sz;
}

/* Verify if total required bits fit within image byte limits */
Result verify_capacity(EncData *data) {
    int capacity = get_bmp_size(data->src_fptr);
    int tag_len = strlen(SECRET_TAG);
    int extn_len = strlen(data->sec_extn);
    data->sec_size = get_size_of_file(data->sec_fptr);

    int total_bits = (tag_len + sizeof(int) + extn_len + sizeof(int) + data->sec_size) * 8;
    return (total_bits < capacity) ? SUCCESS : FAILURE;
}

/* Copy 54 bytes of header info without modification */
Result backup_bmp_header(FILE *src, FILE *dest) {
    char header[54];
    fseek(src, 0, SEEK_SET);
    fread(header, 54, 1, src);
    fwrite(header, 54, 1, dest);
    return SUCCESS;
}

Result embed_tag(char *tag, EncData *data) {
    return embed_data_block(tag, strlen(tag), data->src_fptr, data->out_fptr);
}

/* Generic helper function to encode byte blocks into image pixels via LSB */
Result embed_data_block(char *str_data, int size, FILE *src, FILE *dest) {
    char buf[8];
    for (int i = 0; i < size; i++) {
        fread(buf, 8, 1, src);
        embed_byte_lsb(str_data[i], buf);
        fwrite(buf, 8, 1, dest);
    }
    return SUCCESS;
}

Result embed_extn_size(int size, EncData *data) {
    char buf[32];
    fread(buf, 32, 1, data->src_fptr);
    embed_int_lsb(size, buf);
    fwrite(buf, 32, 1, data->out_fptr);
    return SUCCESS;
}

/* Helper function to encode a 32-bit integer into 32 image bytes */
Result embed_int_lsb(int val, char *buffer) {
    for (int i = 0; i < 32; i++) {
        unsigned int bit = (val >> i) & 1;
        buffer[i] = (buffer[i] & ~1) | bit; /* Clear LSB and assign new bit */
    }
    return SUCCESS;
}

/* Helper function to encode an 8-bit character into 8 image bytes */
Result embed_byte_lsb(char ch, char *buffer) {
    for (int i = 0; i < 8; i++) {
        unsigned int bit = (ch >> i) & 1;
        buffer[i] = (buffer[i] & ~1) | bit; /* Clear LSB and assign new bit */
    }
    return SUCCESS;
}

Result embed_extn(char *extn, EncData *data) {
    return embed_data_block(extn, strlen(extn), data->src_fptr, data->out_fptr);
}

Result embed_file_size(int size, EncData *data) {
    char buf[32];
    fread(buf, 32, 1, data->src_fptr);
    embed_int_lsb(size, buf);
    fwrite(buf, 32, 1, data->out_fptr);
    return SUCCESS;
}

/* Read secret contents dynamically into memory and encode them */
Result embed_file_content(EncData *data) {
    char *content = malloc(data->sec_size);
    if (content == NULL) return FAILURE;
    fseek(data->sec_fptr, 0, SEEK_SET);
    fread(content, data->sec_size, 1, data->sec_fptr);
    Result res = embed_data_block(content, data->sec_size, data->src_fptr, data->out_fptr);
    free(content);
    return res;
}

/* Copy all remaining unmodified pixel bytes from source to stego image */
Result copy_rest_pixels(FILE *src, FILE *dest) {
    int ch;
    while ((ch = fgetc(src)) != EOF) {
        fputc(ch, dest);
    }
    return SUCCESS;
}

/* Main orchestration function for executing all decoding steps sequentially */
Result start_decoding(DecData *data) {
    if (open_decode_file(data) == SUCCESS) {
        printf("Info: Stego image opened.\n");
        printf(YELLOW "\n---------- Decoding Procedure Initiated ----------\n\n" RESET);
        
        /* Skip past the 54-byte header */
        if (jump_bmp_header(data) == SUCCESS) {
            printf("Info: Header skipped.\n");
            
            /* Extract and verify magic string */
            if (extract_tag(data) == SUCCESS) {
                printf("Info: Verified magic string.\n");
                
                /* Extract extension size integer */
                if (extract_extn_size(data) == SUCCESS) {
                    printf("Info: Decoded file extension size.\n");
                    
                    /* Extract extension string and create destination file pointer */
                    if (extract_extn(data) == SUCCESS) {
                        printf("Info: Decoded file extension and file created.\n");
                        
                        /* Extract length size of secret file */
                        if (extract_file_size(data) == SUCCESS) {
                            printf("Info: Decoded file size.\n");
                            
                            /* Extract actual secret file bytes and write to destination */
                            if (extract_file_content(data) == SUCCESS) {
                                printf("Info: Decoded file content.\n");
                                fclose(data->img_fptr);
                                fclose(data->dest_fptr);
                                return SUCCESS;
                            }
                        }
                    }
                }
            }
        }
    }
    return FAILURE;
}

/* Open stego image file for binary reading */
Result open_decode_file(DecData *data) {
    data->img_fptr = fopen(data->img_name, "rb");
    if (data->img_fptr == NULL) {
        perror("fopen stego image");
        return FAILURE;
    }
    return SUCCESS;
}

/* Jump file pointer past 54 bytes of header to reach pixel data */
Result jump_bmp_header(DecData *data) {
    fseek(data->img_fptr, 54, SEEK_SET);
    return SUCCESS;
}

/* Extract magic string tag from image LSBs and cross-check accuracy */
Result extract_tag(DecData *data) {
    char tag_buf[3];
    char img_buf[8];
    int i;
    for (i = 0; i < strlen(SECRET_TAG); i++) {
        fread(img_buf, 8, 1, data->img_fptr);
        tag_buf[i] = extract_byte_lsb(img_buf);
    }
    tag_buf[i] = '\0';
    return (strcmp(tag_buf, SECRET_TAG) == 0) ? SUCCESS : FAILURE;
}

/* Reconstruct a single character byte from 8 image pixel LSBs */
char extract_byte_lsb(char *buffer) {
    char ch = 0;
    for (int i = 0; i < 8; i++) {
        unsigned int bit = buffer[i] & 1;
        ch = ch | (bit << i);
    }
    return ch;
}

Result extract_extn_size(DecData *data) {
    char buf[32];
    fread(buf, 32, 1, data->img_fptr);
    data->extn_len = extract_int_lsb(buf);
    return SUCCESS;
}

/* Reconstruct a 32-bit integer from 32 image pixel LSBs */
int extract_int_lsb(char *buffer) {
    int val = 0;
    for (int i = 0; i < 32; i++) {
        unsigned int bit = buffer[i] & 1;
        val = val | (bit << i);
    }
    return val;
}

/* Extract extension characters, build filename, and open output stream */
Result extract_extn(DecData *data) {
    char extn[10] = {0};
    char img_buf[8];
    int i;
    for (i = 0; i < data->extn_len; i++) {
        fread(img_buf, 8, 1, data->img_fptr);
        extn[i] = extract_byte_lsb(img_buf);
    }
    extn[i] = '\0';

    char final_name[256];
    snprintf(final_name, sizeof(final_name), "%s%s", data->dest_prefix, extn);

    data->dest_fptr = fopen(final_name, "w");
    if (data->dest_fptr == NULL) {
        perror("fopen output destination");
        return FAILURE;
    }
    return SUCCESS;
}

Result extract_file_size(DecData *data) {
    char buf[32];
    fread(buf, 32, 1, data->img_fptr);
    data->data_size = extract_int_lsb(buf);
    return SUCCESS;
}

/* Extract payload data byte-by-byte from image LSBs and save to output file */
Result extract_file_content(DecData *data) {
    char ch;
    char img_buf[8];
    for (int i = 0; i < data->data_size; i++) {
        fread(img_buf, 8, 1, data->img_fptr);
        ch = extract_byte_lsb(img_buf);
        fwrite(&ch, 1, 1, data->dest_fptr);
    }
    return SUCCESS;
}
