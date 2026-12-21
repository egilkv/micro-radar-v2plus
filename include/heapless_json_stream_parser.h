// from https://github.com/tharushaudana/esp-idf-heapless-json-stream-parser
#pragma once

#include <stdio.h>
#include <Arduino.h>
#include <functional>
#include <iostream>
#include <sstream>
#include <cstring>

const int8_t JSON_PTYPE_OBJ = 0;
const int8_t JSON_PTYPE_ARR = 1;

const int8_t JSON_KEY_TYPE_OBJ = 0;
const int8_t JSON_KEY_TYPE_ARR = 1;
const int8_t JSON_KEY_TYPE_NULL = 2;

const int8_t JSON_VAL_TYPE_NULL = -1;
const int8_t JSON_VAL_TYPE_STRING = 0;
const int8_t JSON_VAL_TYPE_DECIMAL = 1;
const int8_t JSON_VAL_TYPE_FLOAT = 2;
const int8_t JSON_VAL_TYPE_BOOL = 3;

const int8_t JSON_ACT_FIND_KEY = 1;
const int8_t JSON_ACT_READ_KEY = 2;
const int8_t JSON_ACT_FIND_COL = 3;
const int8_t JSON_ACT_FIND_VAL = 4;
const int8_t JSON_ACT_READ_VAL = 5;

struct json_key_t
{
    int8_t type = JSON_KEY_TYPE_OBJ; 
    String key = "";

    bool match (const char *s) 
    {
        if (type == JSON_KEY_TYPE_OBJ)
            return strcmp(key.c_str(), s) == 0;
        else 
            return strcmp("[*]", s) == 0;
    }

    bool is_empty() 
    {
        return key.length() == 0;
    }

    String to_str() 
    {
        if (type == JSON_KEY_TYPE_OBJ)
            return key;
        else 
            return "[" + key + "]";
    }

    void set_from_str(String s) 
    {
        const char* str = s.c_str();

        key.clear();

        if (str[0] == '[')
        {
            type = JSON_KEY_TYPE_ARR;
            size_t strl = strlen(str);
            for (size_t i = 0; i < strl; i++)
            {
                if (str[i] != '[' && str[i] != ']') 
                {
                    key += str[i];
                }
            }
        }
        else 
        {
            key.concat(s);
        }
    }
};

struct json_val_t
{
    int8_t type = JSON_VAL_TYPE_NULL; 
    String val;

    bool isEnd() { // end of array
        return type == JSON_VAL_TYPE_NULL;
    }

    template <typename T>
    void get_value(T& destination) {
        if (std::is_same<T, bool>::value) 
        {
            destination = val == "true";
        } 
        else {
            std::istringstream ss(val);
            ss >> destination;
        }
    }
};


/*struct json_path_t
{
    json_key_t keys[20];
    int n_keys = 0;

    void up(json_key_t k)
    {
        if (k.key.length() == 0 || n_keys >= 20) return;
        keys[n_keys++] = k;
    }

    void down()
    {
        n_keys--;
    }

    json_key_t* lkey()
    {
        if (n_keys == 0) return nullptr;
        return &keys[n_keys - 1];
    }

    String k_to_str(json_key_t k) 
    {
        if (k.type == JSON_KEY_TYPE_OBJ)
            return k.key;
        else 
            return "[" + k.key + "]";
    }

    String to_str(json_key_t suffix_key)
    {
        String str = "";

        for (uint8_t i = 0; i < n_keys; i++)
        {
            json_key_t k = keys[i];

            str += k_to_str(k);

            if (i < n_keys - 1)
            {
                str += "/";
            }
        }

        if (suffix_key.key.length() > 0)
        {
            if (str.length() > 0) str += "/";
            str += k_to_str(suffix_key);
        }

        return str;
    }
};*/


struct json_path_t
{
    int n_keys = 0;
    int16_t key_ends[20];
    String keys = "";

    String old_prefix_path_str = "";
    String new_prefix_path_str = "";

    void clear()
    {
        n_keys = 0;
        keys.clear();
        old_prefix_path_str.clear();
        new_prefix_path_str.clear();
    }

    void replace_prefix_path(String old_p, String new_p)
    {
        if (old_p == "/") return;
        old_prefix_path_str = old_p;
        new_prefix_path_str = new_p;
    }

    void up(json_key_t k)
    {
        if (k.key.length() == 0 || n_keys >= 20) return;

        String kstr = k.to_str();

        keys.concat(kstr);

        if (n_keys > 0) 
        {
            key_ends[n_keys] = kstr.length() + key_ends[n_keys - 1];
        }
        else 
        {
            key_ends[n_keys] = kstr.length() - 1;
        }

        n_keys++;
    }

    void down()
    {
        if (n_keys > 1)
        {
            keys.remove(key_ends[n_keys - 2] + 1);            
        } 
        else if (n_keys == 1)
        {
            keys.remove(0);            
        }
        else 
        {
            return;
        }

        n_keys--;
    }

    json_key_t lkey()
    {
        if (n_keys == 0) 
        {
            json_key_t empty_key;
            return empty_key;
        }

        return key_at(n_keys - 1);
    }

    String keystr_at(int16_t i) 
    {
        String kstr;

        if (i == 0)
        {
            kstr = keys.substring(0, key_ends[0] + 1);
        }
        else
        {
            // BUG: kstr = keys.substr(key_ends[i - 1] + 1, key_ends[i] - key_ends[i - 1]);
            kstr = keys.substring(key_ends[i - 1] + 1, key_ends[i] + 1);
        }

        return kstr;
    }

    json_key_t key_at(int16_t i) 
    {
        String kstr = keystr_at(i);
        json_key_t key;// BUG: end of array

        key.set_from_str(kstr);

        return key;
    }

    String to_str()
    {
        String str = "";

        bool prefix_replaced = false;

        for (uint8_t i = 0; i < n_keys; i++)
        {
            json_key_t k = key_at(i);

            str += "/";
            str += k.to_str();

            if (!prefix_replaced && old_prefix_path_str.length() > 0)
            {
                if (str == old_prefix_path_str)
                {
                    if (new_prefix_path_str == "/")
                    {
                        str = "";
                    }
                    else 
                    {
                        str = new_prefix_path_str;
                    }

                    prefix_replaced = true;
                }
            }
        }

        return str;
    }

    String to_str(json_key_t suffix_key)
    {
        String str = to_str();

        if (!suffix_key.is_empty())
        {
            str += "/";
            str += suffix_key.to_str();
        }

        return str;
    }

    bool matchfromend (const char *s, int nth) // match nth from end
    {
        return n_keys > nth && strcmp(keystr_at(n_keys - nth - 1).c_str(), s) == 0; 
    }

    bool match (const char *s) // match last item 
    {
        return matchfromend(s, 0); 
    }

    bool match (const char *s, const char *s2) // match second last and last item 
    {
        return match(s2) && matchfromend(s, 1); 
    }

    bool match (const char *s, const char *s2, const char *s3) // match third last, second last and last item 
    {
        return match(s2, s3) && matchfromend(s, 2);
    }
};

typedef std::function<void(json_path_t, json_key_t, json_val_t)> on_json_stream_data_cb_t;

class json_stream_parser
{
private:
    on_json_stream_data_cb_t _cb_data;

    // current action
    uint8_t _act = JSON_ACT_FIND_VAL; 
    // current parent type (object or array)
    uint8_t _ptype = JSON_PTYPE_OBJ; 
    // current key
    json_key_t _key; 
    // current value
    json_val_t _val; 
    // current depth
    int8_t _depth = -1; 

    json_path_t _path;

    bool _use_cb = false;

    void _notify_data();
    void _notify_end_data();

    void _set_current_ptype(int8_t t);
    void _step_up_path();
    void _step_down_path();
    void _set_arr_key();
    void _increase_arr_key();
    void _clear_current_key();
    void _clear_current_val(int8_t t);
    void _append_current_key(char c);
    void _append_current_val(char c);
    void _sa(int8_t a);
    bool _find_value(char c);
    bool _read_value(char c);
public:
    json_stream_parser(on_json_stream_data_cb_t cb);
    json_stream_parser();

    // these are when not using callback function
    json_path_t path;
    json_key_t key;
    json_val_t value;

    bool parse(char c);
    void replace_prefix_path(String old_p, String new_p);
    void reset();
};

